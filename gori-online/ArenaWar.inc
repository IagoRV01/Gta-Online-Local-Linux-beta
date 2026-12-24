// ---------------------------------------------------------------- Arena War (mpchristmas2018)
// The arena (xs_x18_int_01 at 2800,-3800,100; IPL xs_arena_interior) is dressed the way fm_mission_controller does
// it: one scene set per theme (Set_Dystopian_Scene / Set_Scifi_Scene / Set_Wasteland_Scene), one of its maps
// (Set_Dystopian_01-17, Set_Scifi_01-10, Set_Wasteland_01-10), the crowd (Set_Crowd_A-D), a lighting set and the
// pit fence. Teleporting in does not put you in the interior's room, so the player, the car and the game camera are
// forced into it every frame (else only the sea outside renders).
// Modes, each against bots or online between the players of a job (see "online" below): Carnage (vehicle combat: a
// deathmatch job, kind 2, text "A|theme|map|light|minutes|vehicle|mode|traps"), Hot Bomb (a timed bomb passed by ramming; survive the
// rounds), Here Come the Monsters (a small car against monster trucks) and Games Masters (checkpoints across the
// arena while the bots hunt you). Kills, deaths, Arena Points, cash and RP. Apocalypse, Future Shock and Nightmare
// are the three variants of each arena vehicle.
enum { AW_MENU = 340 };
struct AwTheme { const char *name, *scene, *prefix; int maps; const char *variant; };
static const AwTheme AW_THEMES[] = {{"Apocalypse", "Set_Dystopian_Scene", "Set_Dystopian_", 17, "Apocalypse"},
                                    {"Sci-Fi", "Set_Scifi_Scene", "Set_Scifi_", 10, "Future Shock"},
                                    {"Consumer Wasteland", "Set_Wasteland_Scene", "Set_Wasteland_", 10, "Nightmare"}};
static const struct { const char *name, *set; } AW_LIGHTS[] = {{"Night", "Set_Lights_night"}, {"Evening", "Set_Lights_evening"},
    {"Midday", "Set_Lights_midday"}, {"Morning", "Set_Lights_morning"}, {"Storm", "Set_Lights_storm"}, {"Sandstorm", "Set_Lights_sandstorm"},
    {"Toxic", "Set_Lights_toxic"}, {"Hell", "Set_Lights_hell"}, {"Atlantis", "Set_Lights_atlantis"}, {"Saccharine", "Set_Lights_saccharine"}};
static const int NAW_LIGHTS = (int)(sizeof AW_LIGHTS / sizeof *AW_LIGHTS);
// the interior's turret posts, one entity set per theme (see AwTurretPost)
static const char *const AW_TURRET_SETS[3] = {"Set_Turrets", "Set_Turrets_Scifi", "Set_Turrets_Wasteland"};
// Apocalypse 11 and 13-16 are bare sets (only the base floor at 90.7: their layouts are props in Rockstar's jobs). Checked with awfloors / awview, 2026-10-18.
static bool AwMapBare(int th, int m) { return th == 0 && (m == 10 || (m >= 12 && m <= 15)); }
static int AwFixMap(int th, int m) {   // the next playable map from m on
    int n = AW_THEMES[th].maps;
    m = ((m % n) + n) % n;
    for (int i = 0; i < n && AwMapBare(th, m); ++i) m = (m + 1) % n;
    return m;
}
// each arena vehicle in its three variants (Apocalypse, Future Shock, Nightmare)
static const char *AW_VEHS[][4] = {
    {"Imperator", "imperator", "imperator2", "imperator3"}, {"Dominator", "dominator4", "dominator5", "dominator6"}, {"Issi", "issi4", "issi5", "issi6"},
    {"Slamvan", "slamvan4", "slamvan5", "slamvan6"}, {"Impaler", "impaler2", "impaler3", "impaler4"}, {"ZR380", "zr380", "zr3802", "zr3803"},
    {"Brutus", "brutus", "brutus2", "brutus3"}, {"Bruiser", "bruiser", "bruiser2", "bruiser3"}, {"Sasquatch", "monster3", "monster4", "monster5"},
    {"Cerberus", "cerberus", "cerberus2", "cerberus3"}, {"Deathbike", "deathbike", "deathbike2", "deathbike3"}, {"Scarab", "scarab", "scarab2", "scarab3"}};
static const int NAW_VEHS = (int)(sizeof AW_VEHS / sizeof *AW_VEHS);
enum { AWM_CARNAGE, AWM_HOTBOMB, AWM_MONSTERS, AWM_GAMESMASTERS, AWM_FLAGWAR, AWM_WRECKIT, AWM_TAGTEAM, AWM_BOMBBALL, AWM_BUZZER, AWM_COUNT };
static const struct { const char *name, *desc; } AW_MODES[AWM_COUNT] = {
    {"Carnage", "Wreck the others: most kills wins. Online against the other players, solo against bots."},
    {"Hot Bomb", "A bomb on a timer: ram someone to pass it on. Whoever holds it at zero goes up. Survive the rounds."},
    {"Here Come the Monsters", "Small cars against monster trucks. Stay in one piece until the time runs out."},
    {"Games Masters", "Drive through the checkpoints across the arena while the others hunt you."},
    {"Flag War", "Grab the flag and drive it to your base. Ram the carrier to steal it. The other side has a base too."},
    {"Wreck It", "A race around the arena through its traps: three laps. Repair your car at the pit stop."},
    {"Tag Team", "You and a partner against teams of two. Tag out at the tag zone to swap; the last team standing wins."},
    {"Bomb Ball", "Push the bomb ball into the other team's half before the round's timer runs out, or into their goal for bonus points."},
    {"Buzzer Beater", "Your timer runs down: checkpoints, stunts and wrecks add time. Run out and you're out. Last one standing wins."}};
// The four Arena War modes added 2026-11-07 follow Online's descriptions (gta.wiki, GTABase); their numbers are ours: Wreck It
// 8 checkpoints x 3 laps; Tag Team 2 lives a team, your car repaired up to 75 % in the box; Bomb Ball 60 s rounds, 1 point for
// the other half, 3 for a goal; Buzzer Beater 60 s to start, +10 s a checkpoint, +15 s a wreck you cause, +5 s a jump over
// 1.5 s, -10 s when wrecked.
// Traps: the arena's own trap props, with our own scripted effects (Online's live in Rockstar's job data).
enum { AWT_FLIPPER, AWT_FIRE, AWT_MINE, AWT_SPIKES, AWT_COUNT };
static const char *AW_TRAP_MODELS[AWT_COUNT][3] = {
    {"xs_prop_arena_flipper_large_01a", "xs_prop_arena_flipper_large_01a_sf", "xs_prop_arena_flipper_large_01a_wl"},
    {"xs_prop_arena_pit_fire_01a", "xs_prop_arena_pit_fire_01a_sf", "xs_prop_arena_pit_fire_01a_wl"},
    {"xs_prop_arena_landmine_01a", "xs_prop_arena_landmine_01c_sf", "xs_prop_arena_landmine_01c_wl"},
    {"xs_prop_arena_spikes_01a", "xs_prop_arena_spikes_01a_sf", "xs_prop_arena_spikes_01a"}};
static const int AW_TRAP_COUNT[AWT_COUNT] = {3, 2, 4, 2};
static const float AW_TRAP_RADIUS[AWT_COUNT] = {3.5f, 3.f, 2.4f, 2.6f};
struct AwTrap { int kind = 0, obj = 0, nextAt = 0, until = 0, fire = 0, launched = 0; Vec3 p{}; float h = 0.f;
                int forcedUntil = 0;      // set off from the box's Trap Cam: it acts until then, whatever its own timer says
                bool once = false; };     // a mine dropped by an RC Bandito: it does not come back
static const uint32_t AW_ROOM = 0x113B4A40;   // the arena's room (GET_ROOM_KEY_FROM_ENTITY once inside)
static const Vec3 AW_CENTRE = V3(2800.f, -3800.f, 100.f);
// The VIP box over the arena (2026-11-15), where Online's Spectator Box has its wheel: its own MLO (xs_arena_vip, IPL
// xs_arena_interior_vip, placed at 2799.5 -3930.5 182.2) with a round podium in the middle of the lounge whose top is a
// screen (xs_prop_arena_roulette, 4.3 m across, its texture script_rt_arena_roulette: render target "arena_roulette").
static const uint32_t AW_VIP_ROOM = 0x0449B1EC;   // the lounge's room (GET_ROOM_KEY_FROM_ENTITY there)
struct AwVip {
    int interior = 0, obj = 0, rt = 0; bool rtOn = false, iplMine = false;
    bool active = false, camSet = false; Vec3 at{}; float h = 0.f;   // the podium; you are at it now
    const char *dict = nullptr; int stage = 0;                          // the prize wheel's clips: the one playing
    int t0 = 0, enterEnd = 0, spinAt = 0, spinEnd = 0, stopAt = 0, winEnd = 0, exitEnd = 0;
    const char *win = "win_small_a";
    int fit = 2, full = 0;   // the movie on the screen: 0 as it is, 1 LARGE_RT, 2 SUPER_LARGE_RT; drawn by DRAW_SCALEFORM_MOVIE or its FULLSCREEN form (awvipfit)
};
static AwVip g_vip;
static bool g_awRwCam = false, g_awRwRender = false;   // (render: we turned the script cameras on for it)   // the box's camera on the podium for another player's spin (AwRemoteWheelStart)

enum AwPhase { AWP_NONE, AWP_LOBBY, AWP_COUNTDOWN, AWP_PLAYING, AWP_RESULTS };
struct AwBot { int veh = 0, ped = 0, blip = 0, respawnAt = 0, retaskAt = 0, idleSince = 0;
               int team = 0, lives = 2, cp = 0, finished = 0, timeMs = 60000, cpAt = 0; bool out = false;
               std::string name; unsigned netId = 0; int side = 0, score = 0, kills = 0; bool inBox = false;
               Vec3 gadPt{}; int gadAt = 0, empUntil = 0; };   // team 1: on your side (Bomb Ball); cp/finished: Wreck It; lives: Tag Team; timeMs: Buzzer Beater
struct AwRun {
    int phase = AWP_NONE, theme = 0, map = 0, light = 0, minutes = 5, veh = 0, bots = 4;
    bool host = false, solo = true, ended = false, wasDown = false;
    bool voting = false;   // the next job vote is up (NextJob.inc): it cleans the event up
    int startAt = 0, endAt = 0, resultsUntil = 0, payout = 0, interior = 0, myVeh = 0, downAt = 0, stuckSince = 0;
    float floorZ = 104.f;                                     // this map's main floor (they go from about 100 to 140)
    int kills = 0, deaths = 0, countdownMovie = 0, lastCount = -1;
    int mode = AWM_CARNAGE, score = 0;                          // score: Hot Bomb rounds survived / Games Masters checkpoints
    int bombHolder = -2, bombEnds = 0, lastPass = 0;           // Hot Bomb: -1 you, >= 0 a bot, -2 nobody yet
    std::vector<Vec3> cps; int cpHandle = 0, cpBlip = 0;      // Games Masters
    bool traps = true; std::vector<AwTrap> trapList;
    Vec3 flag{}, myBase{}, botBase{}; int flagCarrier = -3, flagAt = 0, botScore = 0, flagBlip = 0, myBaseBlip = 0, botBaseBlip = 0, lastSteal = 0;   // Flag War: -3 not out yet, -2 on the ground, -1 you, >= 0 a bot
    std::vector<AwBot> botList;
    Vec3 back{}; float backH = 0.f;
    int laps = 3, finishedBots = 0, myPlace = 0, pitAt = 0; Vec3 pit{};                         // Wreck It
    int myLives = 2, boxSince = 0, boxCam = 0, partnerVeh = 0, partnerPed = 0, partnerBlip = 0; bool inBox = false;
    float boxBody = 1000.f, boxEngine = 1000.f; Vec3 tagZone{};                                  // Tag Team
    int ball = 0, ballBlip = 0, roundEnds = 0, goalAt = 0; Vec3 goalMine{}, goalBots{};             // Bomb Ball
    int myTime = 60000, lastTick = 0, airSince = 0; bool myOut = false; std::vector<int> bbCps;    // Buzzer Beater
    // online (every mode between the job's players, 2026-11-11): the job's players in the server's order, my place and side
    // in it, my partner (Tag Team); the host's layout (a member: has it arrived); what was last sent; the claims on the
    // bomb / the flag (0) and on the ball (1): the last one's number and who made it
    std::vector<std::string> roster; int side = 0, rosterIdx = 0; std::string partner;
    bool layout = false; int layoutAskAt = 0, layoutFrom = 0; Vec3 ptA{}, ptB{};
    int stateAt = 0, scoreSent = -1, finSent = 0, passAt = 0, myFinishMs = 0, outAt = 0; std::string stateSent;
    int objSeq[2] = {0, 0}; std::string objBy[2], objText;   // objText: the bomb's / flag's last claim, for a member who asks again
    std::string ballOwner; int ballSendAt = 0, ballClaimAt = 0; std::map<int, int> bbTaken;
    unsigned jobId = 0;   // the job this event is (a member's event ends when that job does)
    int trapCam = -1, trapCamAt = 0;   // the box's Trap Cam: the trap looked at (-1: the box's own view), when it can be used again
    // the box's Arena War Wheel and its gadgets: which one is on (AWG_*), its car / prop / camera, its turn's end, the RC
    // Bandito's mines, the next use, the next message; the drone's / turret's aim and place; the wheel's spins and prize
    int gadget = 0, gadgetVeh = 0, gadgetObj = 0, gadgetCam = 0, gadgetUntil = 0, gadgetMines = 0, gadgetNext = 0, gadgetSendAt = 0, turretAt = 0;
    float gadYaw = 0.f, gadPitch = 0.f; Vec3 gadPos{};
    int wheelSpins = 0, wheelUntil = 0, wheelPrize = -1, wheelValue = 0;
    int wheelMovie = 0, wheelSeg = 0, wheelLabelAt = 0, wheelTee = -1;   // (a tee won: its design)   // Arena War's own wheel (SPIN_THE_WHEEL), its target segment, when the prize is named
    int empUntil = 0, empFxAt = 0; Vec3 empFxPt{};   // a drone's pulse: my engine is out until then; its flash
    std::string hitBy; int hitAt = 0;                 // the player whose turret last hit my car
    bool noPay = false;   // the job was closed, not passed (its host left): nobody is paid
    bool viewer = false; int watchSentAt = 0;   // I only watch this event (the spectator box from its start); when the server was last told
};
static AwRun g_aw;
static int g_awSel[8] = {0, 0, 0, 0, 2, 0, 0, 1};   // menu choices: theme, map, light, vehicle, bots (x2), minutes index, mode, traps
// Watching only (2026-11-13). A player who joins another's event as a spectator is in its job but not in the event: no
// car, no side, no place in the standings, no pay (the server is told: RaceProgress finish -1, API v15). It goes straight
// to the spectator box with its Trap Cam, wheel and gadgets. It says so to everyone from the lobby on ("awv" name|1,
// every 2 s; name|0 if it plays after all), so every game leaves it out of the sides.
static int g_awWatch = 0;   // my choice for the events I join: 0 contender, 1 spectator
static std::set<std::string> g_awViewers; static unsigned g_awViewersJob = 0;   // who only watches, in that job
static bool AwCanWatch() { return LO().apiVersion && LO().apiVersion() >= 15 && LO().sendPlayerMessage && LO().raceProgress; }
static bool AwViewer(const std::string &name) { return g_awViewersJob && g_awViewersJob == g_coop.id && g_awViewers.count(name) > 0; }
static void AwViewerSet(const std::string &name, bool on) {
    if (g_awViewersJob != g_coop.id) { g_awViewers.clear(); g_awViewersJob = g_coop.id; }
    if (on) g_awViewers.insert(name); else g_awViewers.erase(name);
}
static const int AW_MINUTES[] = {5, 10, 15};

static std::string AwModel(int theme, int veh) { return AW_VEHS[veh][1 + theme]; }

// ---- the arena itself
static int AwLoadArena(int theme, int map, int light) {
    const InteriorDef *d = FindInterior("arena");
    if (!d) return 0;
    int id = LoadInterior(*d);
    if (!id) return 0;
    for (const AwTheme &t : AW_THEMES) {   // everything off, then the chosen dressing on
        N(N_DEACTIVATE_INTERIOR_ENTITY_SET, id, t.scene);
        for (int i = 1; i <= t.maps; ++i) { char nm[40]; std::snprintf(nm, sizeof nm, "%s%02d", t.prefix, i); N(N_DEACTIVATE_INTERIOR_ENTITY_SET, id, nm); }
    }
    for (auto &l : AW_LIGHTS) N(N_DEACTIVATE_INTERIOR_ENTITY_SET, id, l.set);
    for (const char *c : {"Set_Crowd_A", "Set_Crowd_B", "Set_Crowd_C", "Set_Crowd_D"}) { N(N_ACTIVATE_INTERIOR_ENTITY_SET, id, c); N(N_SET_INTERIOR_ENTITY_SET_TINT_INDEX, id, c, theme + 1); }
    const AwTheme &t = AW_THEMES[theme];
    char nm[40]; std::snprintf(nm, sizeof nm, "%s%02d", t.prefix, map + 1);
    N(N_ACTIVATE_INTERIOR_ENTITY_SET, id, t.scene);
    N(N_ACTIVATE_INTERIOR_ENTITY_SET, id, nm);
    N(N_ACTIVATE_INTERIOR_ENTITY_SET, id, AW_LIGHTS[light].set);
    N(N_ACTIVATE_INTERIOR_ENTITY_SET, id, "Set_Pit_Fence_Closed");
    for (int i = 0; i < 3; ++i) {   // the theme's turret posts on top of the stands
        if (i == theme) N(N_ACTIVATE_INTERIOR_ENTITY_SET, id, AW_TURRET_SETS[i]); else N(N_DEACTIVATE_INTERIOR_ENTITY_SET, id, AW_TURRET_SETS[i]);
    }
    N(N_REFRESH_INTERIOR, id);
    Log("arena: %s, map %s, lights %s (interior %d)", t.name, nm, AW_LIGHTS[light].set, id);
    return id;
}
static void AwForceRoom() {   // every frame in the arena: player, car and camera in its room
    if (!g_aw.interior) return;
    if (g_vip.active && g_vip.interior) N(N_FORCE_ROOM_FOR_ENTITY, Me(), g_vip.interior, AW_VIP_ROOM);   // up at the VIP box's wheel
    else N(N_FORCE_ROOM_FOR_ENTITY, Me(), g_aw.interior, AW_ROOM);
    if (Exists(g_aw.myVeh)) N(N_FORCE_ROOM_FOR_ENTITY, g_aw.myVeh, g_aw.interior, AW_ROOM);
    for (auto &b : g_aw.botList) if (Exists(b.veh)) N(N_FORCE_ROOM_FOR_ENTITY, b.veh, g_aw.interior, AW_ROOM);
    for (auto &t : g_aw.trapList) if (Exists(t.obj)) N(N_FORCE_ROOM_FOR_ENTITY, t.obj, g_aw.interior, AW_ROOM);
    if (Exists(g_aw.gadgetVeh)) N(N_FORCE_ROOM_FOR_ENTITY, g_aw.gadgetVeh, g_aw.interior, AW_ROOM);
    if (Exists(g_aw.gadgetObj)) N(N_FORCE_ROOM_FOR_ENTITY, g_aw.gadgetObj, g_aw.interior, AW_ROOM);
    if ((g_vip.active || g_awRwCam) && g_vip.interior) N(N_FORCE_ROOM_FOR_GAME_VIEWPORT, g_vip.interior, AW_VIP_ROOM);
    else N(N_FORCE_ROOM_FOR_GAME_VIEWPORT, g_aw.interior, AW_ROOM);
    N(N_SET_RADAR_AS_INTERIOR_THIS_FRAME, Joaat("xs_x18_int_01"), AW_CENTRE.x, AW_CENTRE.y, 0, 0);
    N(N_HIDE_MINIMAP_EXTERIOR_MAP_THIS_FRAME);
}
// Each map has its floor at its own height (about 100 to 140, over the bare base at 90.7) and bridges, roofs and
// ramps on top: every surface down a column, and the map's floor is the height found most often across the arena.
// A ray down against the map (world collision only): GET_GROUND_Z_FOR_3D_COORD finds nothing in the arena's interior now
// (every probe failed, 2026-11-07), the ray sees its floors.
static float AwRayDown(float x, float y, float top) {
    int t = N<int>(N_START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE, x, y, top, x, y, 85.f, 1, Me(), 7);
    int hit = 0, ent = 0; Vec3 end{}, nrm{};
    if (t) N<int>(N_GET_SHAPE_TEST_RESULT, t, &hit, &end, &nrm, &ent);
    if (hit && end.z > 85.f) return end.z;
    float gz = GroundAt(x, y, top, -1000.f);   // the old way, should the ray miss
    return gz;
}
static std::vector<float> AwSurfaces(float x, float y) {
    std::vector<float> out;
    float top = 170.f;
    for (float t : {170.f, 150.f, 145.f, 135.f}) if (AwRayDown(x, y, t) > 92.f) { top = t; break; }   // some start heights find nothing
    for (int i = 0; i < 6; ++i) {
        float gz = AwRayDown(x, y, top);
        if (gz < 92.f) break;   // the bare base under every map
        out.push_back(gz);
        top = gz - 1.5f;
    }
    return out;
}
static float AwFindFloor() {
    std::map<int, std::pair<int, float>> bins;   // 1 m bins: count, sum
    for (float dx = -40.f; dx <= 40.f; dx += 8.f)
        for (float dy = -40.f; dy <= 40.f; dy += 8.f)
            for (float gz : AwSurfaces(AW_CENTRE.x + dx, AW_CENTRE.y + dy)) { auto &b = bins[(int)std::floor(gz)]; ++b.first; b.second += gz; }
    int most = 0;
    for (auto &[k, b] : bins) most = std::max(most, b.first);
    float z = 104.f;   // the lowest big level (raised rings, decks and roofs can cover as much)
    for (auto &[k, b] : bins) if (b.first * 10 >= most * 4) { z = b.second / b.first; break; }
    std::string h;
    for (auto &[k, b] : bins) if (b.first >= 4) h += " " + std::to_string(k) + ":" + std::to_string(b.first);
    Log("arena floor %.1f (heights:%s)", z, h.c_str());
    return z;
}
static float AwSurfaceNear(float x, float y, float z, float tol) {   // the surface in that column closest to z (within tol), or -1000
    float best = -1000.f;
    for (float gz : AwSurfaces(x, y)) if (std::fabs(gz - z) <= tol && std::fabs(gz - z) < std::fabs(best - z)) best = gz;
    return best;
}
static Vec3 AwSpawnPoint(float &heading) {   // on the map's floor around the centre, level (not on a ramp), facing in
    float fz = g_aw.floorZ;
    for (int tries = 0; tries < 50; ++tries) {
        float a = (float)Rand(6283) / 1000.f, r = 8.f + (float)Rand(tries < 30 ? 24 : 40);
        float x = AW_CENTRE.x + std::cos(a) * r, y = AW_CENTRE.y + std::sin(a) * r;
        float gz = AwSurfaceNear(x, y, fz, tries < 35 ? 0.8f : 3.f);
        if (gz < -999.f) continue;
        bool clear = true;   // and not right on top of the slopes: the ground 3 m around is level too
        for (int k = 0; k < 4 && clear; ++k) clear = AwSurfaceNear(x + (k == 0 ? 3.f : k == 1 ? -3.f : 0.f), y + (k == 2 ? 3.f : k == 3 ? -3.f : 0.f), gz, 0.8f) > -999.f;
        if (!clear && tries < 45) continue;
        heading = std::atan2(-(AW_CENTRE.x - x), AW_CENTRE.y - y) * 180.f / 3.14159265f;
        return V3(x, y, gz + 1.0f);
    }
    heading = 0.f;
    return V3(AW_CENTRE.x, AW_CENTRE.y, fz + 1.5f);
}
static int AwCar(const std::string &model, Vec3 p, float h) {
    uint32_t m = Joaat(model.c_str());
    if (!LoadModel(m)) { m = Joaat("imperator"); if (!LoadModel(m)) return 0; }
    int v = N<int>(N_CREATE_VEHICLE, m, p.x, p.y, p.z, h, 0, 0, 0);
    N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m);
    if (!v) return 0;
    N(N_SET_ENTITY_AS_MISSION_ENTITY, v, 1, 1);
    N(N_SET_VEHICLE_MOD_KIT, v, 0);
    N(N_FORCE_ROOM_FOR_ENTITY, v, g_aw.interior, AW_ROOM);
    N<int>(N_SET_VEHICLE_ON_GROUND_PROPERLY, v, 5.0f);
    return v;
}
static Vec3 AwTrackAt(int i);
static void AwPlacePlayer() {   // a fresh car on the floor; your own arena vehicle's mods if you own that model
    float h = 0.f;
    Vec3 p = AwSpawnPoint(h);
    if (g_aw.mode == AWM_WRECKIT && g_aw.phase == AWP_PLAYING && g_aw.cps.size() > 1) {   // Wreck It: back where you last passed, facing on
        Vec3 c = AwTrackAt(g_aw.score), nx = AwTrackAt(g_aw.score + 1);
        p = V3(c.x, c.y, c.z); h = std::fmod(std::atan2(-(nx.x - c.x), nx.y - c.y) * 57.2958f + 360.f, 360.f);
    }
    if (Exists(g_aw.myVeh)) DeleteEntity(g_aw.myVeh);
    std::string model = g_aw.mode == AWM_MONSTERS ? AwModel(g_aw.theme, !g_aw.solo && g_aw.side == 1 ? 8 : 2) : AwModel(g_aw.theme, g_aw.veh);   // the monsters' prey: an Issi
    g_aw.myVeh = AwCar(model, p, h);
    for (auto &g : g_garage) if (g.model == model && !g.data.empty() && Exists(g_aw.myVeh)) { ApplyVehicle(g_aw.myVeh, g.data); break; }
    N(N_SET_ENTITY_COORDS, Me(), p.x, p.y, p.z + 1.f, 0, 0, 0, 0);
    N(N_FORCE_ROOM_FOR_ENTITY, Me(), g_aw.interior, AW_ROOM);
    if (Exists(g_aw.myVeh)) N(N_SET_PED_INTO_VEHICLE, Me(), g_aw.myVeh, -1);
    N(N_SET_ENTITY_HEALTH, Me(), N<int>(N_GET_ENTITY_MAX_HEALTH, Me()), 0, 0);
    N(N_SET_PLAYER_WANTED_LEVEL, Player(), 0, 0); N(N_SET_PLAYER_WANTED_LEVEL_NOW, Player(), 0);
}

// ---- bots (solo): arena vehicles driven at you
static Vec3 AwTrackAt(int i) { int n = (int)g_aw.cps.size(); return n ? g_aw.cps[(size_t)(((i % n) + n) % n)] : AW_CENTRE; }
static void AwGridPlace(int veh, int slot) {   // Wreck It: on the start line, two by two, facing the first checkpoint
    if (!Exists(veh) || g_aw.cps.size() < 2) return;
    Vec3 a = AwTrackAt(0), b = AwTrackAt(1);
    float dx = b.x - a.x, dy = b.y - a.y, l = std::max(0.1f, std::hypot(dx, dy)); dx /= l; dy /= l;
    float back = 4.f + 5.f * (slot / 2), side = slot % 2 ? 3.f : -3.f;
    float x = a.x - dx * back + dy * side, y = a.y - dy * back - dx * side;
    auto level = [](float px, float py, float pz) {   // the floor there, flat 2.5 m around (not a ramp, not under a wreck)
        float gz = AwSurfaceNear(px, py, pz, 1.2f);
        if (gz < -999.f) return -1000.f;
        for (int k = 0; k < 4; ++k) if (AwSurfaceNear(px + (k == 0 ? 2.5f : k == 1 ? -2.5f : 0.f), py + (k == 2 ? 2.5f : k == 3 ? -2.5f : 0.f), gz, 0.6f) < -999.f) return -1000.f;
        return gz;
    };
    float z = level(x, y, a.z - 1.f);
    for (int t = 0; z < -999.f && t < 24; ++t) {   // that spot is no good: rings around the start
        float ang = t * 0.785f, r = 6.f + 4.f * (t / 8);
        x = a.x + std::cos(ang) * r; y = a.y + std::sin(ang) * r;
        z = level(x, y, a.z - 1.f);
    }
    N(N_SET_ENTITY_COORDS, veh, x, y, (z > -999.f ? z : a.z - 0.5f) + 0.6f, 0, 0, 0, 0);
    N(N_SET_ENTITY_HEADING, veh, std::fmod(std::atan2(-dx, dy) * 57.2958f + 360.f, 360.f));
}
static void AwSpawnBot(AwBot &b) {
    if (!b.name.empty()) return;   // another player (online): LocalOnline draws it
    HostileGroup();
    float h = 0.f;
    Vec3 p = AwSpawnPoint(h);
    b.veh = AwCar(AwModel(g_aw.theme, g_aw.mode == AWM_MONSTERS ? 8 : Rand(NAW_VEHS - 2)), p, h);   // Sasquatches for the monsters; no Deathbike / Scarab
    if (!b.veh) return;
    uint32_t pm = Joaat("a_m_y_motox_01");
    if (!LoadModel(pm)) return;
    b.ped = N<int>(N_CREATE_PED_INSIDE_VEHICLE, b.veh, 4, pm, -1, 0, 0);
    N(N_SET_MODEL_AS_NO_LONGER_NEEDED, pm);
    N(N_SET_ENTITY_AS_MISSION_ENTITY, b.ped, 1, 1);
    N(N_SET_PED_RELATIONSHIP_GROUP_HASH, b.ped, b.team == 1 ? Joaat("PLAYER") : g_hostile);   // on your side: the player's group
    N(N_SET_PED_COMBAT_ATTRIBUTES, b.ped, 3, 0);   // never get out
    N(N_SET_DRIVER_ABILITY, b.ped, 1.0f); N(N_SET_DRIVER_AGGRESSIVENESS, b.ped, 1.0f);
    N(N_SET_PED_KEEP_TASK, b.ped, 1);
    b.blip = N<int>(N_ADD_BLIP_FOR_ENTITY, b.veh);
    N(N_SET_BLIP_COLOUR, b.blip, b.team == 1 ? 3 : 1); N(N_SET_BLIP_SCALE, b.blip, 0.8f);
    b.retaskAt = 0; b.respawnAt = 0;
    if (g_aw.mode == AWM_WRECKIT && g_aw.phase == AWP_PLAYING) {   // back on the track where it last passed
        Vec3 c = AwTrackAt(b.cp), nx = AwTrackAt(b.cp + 1);
        N(N_SET_ENTITY_COORDS, b.veh, c.x, c.y, c.z + 0.5f, 0, 0, 0, 0);
        N(N_SET_ENTITY_HEADING, b.veh, std::fmod(std::atan2(-(nx.x - c.x), nx.y - c.y) * 57.2958f + 360.f, 360.f));
    }
}
static void AwRemoveBot(AwBot &b) {   // its car and driver go; who it is (team, lives, progress, time) stays
    if (!b.name.empty()) return;   // another player (online): not ours to remove
    RemoveBlip(b.blip);
    if (Exists(b.ped)) DeleteEntity(b.ped);
    if (Exists(b.veh)) DeleteEntity(b.veh);
    AwBot keep = AwBot();
    keep.team = b.team; keep.lives = b.lives; keep.cp = b.cp; keep.finished = b.finished; keep.timeMs = b.timeMs; keep.out = b.out; keep.cpAt = b.cpAt;
    b = keep;
}
static void AwBotsTick() {
    int me = Me(), mine = g_aw.myVeh;
    for (auto &b : g_aw.botList) {
        if (b.out) continue;
        if (b.respawnAt) { if (Now() >= b.respawnAt) AwSpawnBot(b); continue; }
        if (!Exists(b.veh)) { b.respawnAt = Now() + 4000; continue; }
        bool dead = Dead(b.veh) || !Exists(b.ped) || Dead(b.ped) || !NB(N<int>(N_IS_VEHICLE_DRIVEABLE, b.veh, 0));
        if (dead) {
            bool mineKill = NB(N<int>(N_HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY, b.veh, me, 1)) || (Exists(mine) && NB(N<int>(N_HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY, b.veh, mine, 1)))
                         || (Exists(b.ped) && N<int>(N_GET_PED_SOURCE_OF_DEATH, b.ped) == me);
            int pv = g_aw.partnerVeh;   // Tag Team: your partner's wrecks count for your team
            if (!mineKill && Exists(pv)) mineKill = NB(N<int>(N_HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY, b.veh, pv, 1));
            if (b.team == 1) mineKill = false;
            if (mineKill) {
                ++g_aw.kills; Sound("Kill_List_Score", "DLC_AW_Frontend_Sounds");
                if (g_aw.mode == AWM_BUZZER) { g_aw.myTime += 15000; b.timeMs -= 10000; Notify("~g~+15 s~s~  Bot wrecked"); }
                else Notify("~r~Bot wrecked~s~  +10 AP");
            } else if (g_aw.mode == AWM_BUZZER) b.timeMs -= 10000;
            RemoveBlip(b.blip);
            if (Exists(b.veh)) N(N_EXPLODE_VEHICLE, b.veh, 1, 0);
            Wait(0);
            AwRemoveBot(b);
            if (g_aw.mode == AWM_TAGTEAM && --b.lives <= 0) { b.out = true; Notify("~g~A team is out!"); continue; }   // its partner comes in, or the team is out
            b.respawnAt = Now() + 4000;
            continue;
        }
        if (NB(N<int>(N_IS_VEHICLE_STUCK_ON_ROOF, b.veh)) || NB(N<int>(N_IS_VEHICLE_STUCK_TIMER_UP, b.veh, 3, 5000))) {   // flipped or wedged: back in play
            AwRemoveBot(b);
            AwSpawnBot(b);
            continue;
        }
        if (Pos(b.veh).z < g_aw.floorZ - 6.f && Pos(b.veh).z < 99.f) { AwRemoveBot(b); AwSpawnBot(b); continue; }   // fell through the floor
        bool idle = N<float>(N_GET_ENTITY_SPEED, b.veh) < 1.f && Dist(Pos(b.veh), Pos(me)) > 25.f && !b.finished;   // parked far away (lost the path): back in play
        if (!idle) b.idleSince = 0;
        else if (!b.idleSince) b.idleSince = Now();
        else if (Now() - b.idleSince > 8000) { AwRemoveBot(b); AwSpawnBot(b); continue; }
        if (Now() >= b.retaskAt && (g_aw.mode == AWM_WRECKIT || g_aw.mode == AWM_BOMBBALL || g_aw.mode == AWM_BUZZER || g_aw.mode == AWM_TAGTEAM)) {
            Vec3 to{}; bool coords = false; int target = g_aw.mode == AWM_TAGTEAM && g_aw.inBox && Exists(g_aw.partnerPed) ? g_aw.partnerPed : me;
            if (g_aw.mode == AWM_WRECKIT) {   // the race: the next checkpoint (finished: it stops)
                if (b.finished) { N(N_TASK_VEHICLE_TEMP_ACTION, b.ped, b.veh, 1, 3000); b.retaskAt = Now() + 3000; continue; }
                to = AwTrackAt(b.cp + 1); coords = true;
            } else if (g_aw.mode == AWM_BOMBBALL && Exists(g_aw.ball)) {   // from behind the ball, towards the other side's goal
                Vec3 bp = Pos(g_aw.ball), goal = b.team == 1 ? g_aw.goalBots : g_aw.goalMine;
                float dx = goal.x - bp.x, dy = goal.y - bp.y, l = std::max(0.1f, std::hypot(dx, dy));
                to = V3(bp.x - dx / l * 2.f, bp.y - dy / l * 2.f, bp.z); coords = true;
            } else if (g_aw.mode == AWM_BUZZER && b.timeMs < 25000 && !g_aw.bbCps.empty()) {   // short of time: the nearest checkpoint
                float best = 1e9f;
                for (size_t k = 0; k < g_aw.bbCps.size(); ++k) { Vec3 c = g_aw.cps[(size_t)g_aw.bbCps[k]]; float d = Dist(c, Pos(b.veh)); if (d < best) { best = d; to = c; } }
                coords = true;
            }
            if (coords) N(N_TASK_VEHICLE_MISSION_COORS_TARGET, b.ped, b.veh, to.x, to.y, to.z, 4, g_aw.mode == AWM_BOMBBALL ? 26.f : 32.f, 786469, 1.f, 200.f, 1);
            else N(N_TASK_VEHICLE_MISSION_PED_TARGET, b.ped, b.veh, target, 6, 32.f, 786469, 3.f, 1.f, 1);
            b.retaskAt = Now() + (g_aw.mode == AWM_BOMBBALL ? 800 : 1500);
            continue;
        }
        if (Now() >= b.retaskAt) {   // after you, again and again; in Hot Bomb the holder hunts and everybody else runs from it
            int target = me, mission = 6;
            if (g_aw.mode == AWM_HOTBOMB) {
                int idx = (int)(&b - g_aw.botList.data());
                if (g_aw.bombHolder >= 0 && g_aw.bombHolder != idx && Exists(g_aw.botList[g_aw.bombHolder].ped)) { target = g_aw.botList[g_aw.bombHolder].ped; mission = 8; }
                else if (g_aw.bombHolder == -1) mission = 8;
            }
            int idx2 = (int)(&b - g_aw.botList.data());
            if (g_aw.mode == AWM_FLAGWAR && (g_aw.flagCarrier == -2 || g_aw.flagCarrier == idx2)) {   // the flag on the ground: race for it; carrying it: home (the others go for you)
                Vec3 to = g_aw.flagCarrier == idx2 ? g_aw.botBase : g_aw.flag;
                N(N_TASK_VEHICLE_MISSION_COORS_TARGET, b.ped, b.veh, to.x, to.y, to.z, 4, 30.f, 786469, 2.f, 200.f, 1);   // straight at it: no road nodes in the arena
                b.retaskAt = Now() + 1500;
                continue;
            }
            N(N_TASK_VEHICLE_MISSION_PED_TARGET, b.ped, b.veh, target, mission, 32.f, 786469, mission == 8 ? 60.f : 3.f, 1.f, 1);
            b.retaskAt = Now() + (g_aw.mode == AWM_HOTBOMB || g_aw.mode == AWM_FLAGWAR ? 1500 : 5000);
        }
    }
}

// ---- traps
// ---- online: every mode between the players of the job (2026-11-11)
// The job is a scored event (LocalOnline job kind 4; Carnage stays a deathmatch, kind 2): each game sends its score to
// the server (RaceProgress), which ranks the players and pays them by position. The other players stand where the bots
// do: an AwBot each, named, its car the one LocalOnline draws for it, its progress (checkpoints, lives, time, out) from
// its "aws" messages. The host lays the event out (checkpoints, traps, the pit, the tag zone, bases, goals) and sends
// it ("awl", "awt", "awp"; a member asks again with "awq", and makes its own after 12 s without one). The things
// everybody shares go by claims ("awo"): the bomb and the flag are one group, the ball's owner another; each claim
// carries a number one higher than the last seen, and of two with the same number the one from the player whose name
// sorts first stands, so every game ends up agreeing. What a player's own game decides: its checkpoints, its wrecks and
// who caused them ("awe w"), the bomb while it holds it, the flag while it carries it. The host's game decides the
// rounds: who gets the bomb, where the flag comes out, Bomb Ball's goals and round timer, Buzzer Beater's checkpoints.
static const std::string &AwMyName() {
    if (g_myName.empty() && LO().getPlayerName) { char b[64] = {0}; LO().getPlayerName(b, sizeof b); g_myName = b; }
    return g_myName;
}
static bool AwRemote(const AwBot &b) { return !b.name.empty(); }
static bool AwSend(const char *kind, const std::string &text, unsigned to = 0) {
    return !g_aw.solo && LO().sendPlayerMessage && LO().sendPlayerMessage(to, kind, text.c_str());
}
// a point as three whole numbers: decimetres from the arena's centre
static std::string AwPt(const Vec3 &p) {
    char b[48];
    std::snprintf(b, sizeof b, "%d,%d,%d", (int)std::lround((p.x - AW_CENTRE.x) * 10.f), (int)std::lround((p.y - AW_CENTRE.y) * 10.f), (int)std::lround((p.z - AW_CENTRE.z) * 10.f));
    return b;
}
static bool AwPtOf(const std::string &t, Vec3 &p) {
    std::vector<std::string> f = Split(t, ',');
    if (f.size() < 3) return false;
    p = V3(AW_CENTRE.x + std::atoi(f[0].c_str()) / 10.f, AW_CENTRE.y + std::atoi(f[1].c_str()) / 10.f, AW_CENTRE.z + std::atoi(f[2].c_str()) / 10.f);
    return true;
}
static int AwWho(const std::string &name) {   // -1 you, >= 0 that player's place in botList, -2 nobody known
    if (name.empty()) return -2;
    if (name == AwMyName()) return -1;
    for (size_t i = 0; i < g_aw.botList.size(); ++i) if (g_aw.botList[i].name == name) return (int)i;
    return -2;
}
static std::string AwNameOf(int who) { return who == -1 ? AwMyName() : who >= 0 && who < (int)g_aw.botList.size() ? g_aw.botList[(size_t)who].name : std::string(); }
static std::string AwLabel(int who) {   // for the HUD: YOU, a player's name, BOT
    if (who == -1) return "YOU";
    if (who < 0 || who >= (int)g_aw.botList.size() || g_aw.botList[(size_t)who].name.empty()) return who >= 0 ? "BOT" : "-";
    std::string n = g_aw.botList[(size_t)who].name.substr(0, 12);
    for (char &c : n) c = (char)std::toupper((unsigned char)c);
    return n;
}
// the sides: Flag War and Bomb Ball are two teams; Here Come the Monsters has a monster for every two small cars; Tag
// Team pairs the players up from four on (fewer: everyone alone); everything else is everyone for themselves
static int AwSideOf(int idx, int n) {
    if (g_aw.mode == AWM_FLAGWAR || g_aw.mode == AWM_BOMBBALL) return idx % 2;
    if (g_aw.mode == AWM_MONSTERS) return idx % 3 == 1 ? 1 : 0;
    if (g_aw.mode == AWM_TAGTEAM) return n >= 4 ? idx / 2 : idx;
    return idx;
}
static void AwPeersTick(bool now = false) {
    static int at = 0;
    if (g_aw.solo) return;
    if (now || Now() >= at) {   // once a second: who is in the job
        at = Now() + 1000;
        const std::string &me = AwMyName();
        std::vector<std::string> cur;   // its host, then its members
        auto add = [&](std::string n) { if (n == "you") n = me; if (!n.empty() && !AwViewer(n) && std::find(cur.begin(), cur.end(), n) == cur.end()) cur.push_back(n); };   // (not those who only watch)
        add(g_coop.hosting || g_coop.host == "you" ? me : g_coop.host);
        for (auto &n : Split(g_coop.members, ',')) add(n);
        bool listed = g_coop.id && g_coop.status <= COOP_RUNNING;
        if (listed) for (auto &n : cur) if (std::find(g_aw.roster.begin(), g_aw.roster.end(), n) == g_aw.roster.end()) g_aw.roster.push_back(n);   // only ever longer: the sides stay
        g_aw.roster.erase(std::remove_if(g_aw.roster.begin(), g_aw.roster.end(), [](const std::string &r) { return AwViewer(r); }), g_aw.roster.end());   // (but for one who turned out to only watch)
        int n = (int)g_aw.roster.size();
        std::string players = LO().getPlayers ? CoopFetch(LO().getPlayers) : std::string();
        for (int i = 0; i < n; ++i) {
            const std::string name = g_aw.roster[(size_t)i];
            if (name == me) { g_aw.rosterIdx = i; g_aw.side = AwSideOf(i, n); continue; }
            int w = AwWho(name);
            if (w < 0) { AwBot nb; nb.name = name; g_aw.botList.push_back(nb); w = (int)g_aw.botList.size() - 1; }
            AwBot &b = g_aw.botList[(size_t)w];
            b.side = AwSideOf(i, n);
            for (auto &line : Split(players, '\n')) {
                std::vector<std::string> f = Split(line, '|');
                if (f.size() >= 2 && f[1] == name) b.netId = (unsigned)std::strtoul(f[0].c_str(), nullptr, 10);
            }
            if (listed && !b.out && std::find(cur.begin(), cur.end(), name) == cur.end()) { b.out = true; Notify("~b~" + name + "~s~ left the event."); }
        }
        g_aw.partner.clear();
        for (auto &b : g_aw.botList) {
            if (AwRemote(b) && AwViewer(b.name)) { if (!b.out) Notify("~b~" + b.name + "~s~ watches from the box."); b.out = true; b.side = -100; }   // was taken for a contender at first
            b.team = b.side == g_aw.side ? 1 : 0;
            if (g_aw.mode == AWM_TAGTEAM && b.team == 1) g_aw.partner = b.name;
        }
    }
    for (auto &b : g_aw.botList) {   // every frame: the car LocalOnline draws for each of them
        int ped = b.netId && LO().getPlayerPed ? LO().getPlayerPed(b.netId) : 0;
        b.ped = ped && Exists(ped) ? ped : 0;
        b.veh = b.ped && NB(N<int>(N_IS_PED_IN_ANY_VEHICLE, b.ped, 0)) ? N<int>(N_GET_VEHICLE_PED_IS_IN, b.ped, 0) : 0;
    }
}
static int AwPeerFrom(unsigned from, const std::string &name) {   // who sent a message: by its netId, else by the name in it
    for (size_t i = 0; i < g_aw.botList.size(); ++i) if (from && g_aw.botList[i].netId == from) return (int)i;
    int w = AwWho(name);
    return w >= 0 ? w : -2;
}
// a claim on the bomb / the flag (group 0) or on the ball (group 1): what, whose, where, how long
static void AwClaim(char what, const std::string &name, const Vec3 &p, int ms) {
    int g = what == 'k' ? 1 : 0;
    g_aw.objBy[g] = AwMyName();
    std::string t = std::to_string(++g_aw.objSeq[g]) + "|" + std::string(1, what) + "|" + name + "|" + AwPt(p) + "|" + std::to_string(ms) + "|" + AwMyName();
    if (g == 0) g_aw.objText = t;
    AwSend("awo", t);
}
// what the server ranks the players of a scored event by
static int AwScoreNow() {
    switch (g_aw.mode) {
    case AWM_BUZZER: return std::max(0, ((g_aw.outAt ? g_aw.outAt : std::min(Now(), g_aw.endAt)) - g_aw.startAt) / 1000);   // the seconds you lasted
    case AWM_MONSTERS: return g_aw.side == 1 ? 10 * g_aw.kills : std::max(0, 100 - 10 * g_aw.deaths);
    case AWM_TAGTEAM: return (g_aw.myOut ? 0 : 100 * g_aw.myLives) + g_aw.kills;
    default: return std::max(0, g_aw.score);
    }
}
static std::vector<DmScore> g_awScores;   // the server's standings, kept for the results (they go when the job closes)
static void AwStateTick(bool force = false) {   // my progress to the others ("aws": at once when it changes, every 2 s anyway), my score to the server
    if (g_aw.solo) return;
    int now = Now();
    if (g_aw.viewer) {   // only watching: the server is told so (not ranked, not paid); its standings kept for the results
        if (force || now - g_aw.watchSentAt >= 3000) {
            g_aw.watchSentAt = now;
            if (LO().raceProgress) LO().raceProgress(0, -1);
            std::vector<DmScore> sc = DmScores();
            if (!sc.empty()) g_awScores = sc;
        }
        return;
    }
    char key[200];
    std::snprintf(key, sizeof key, "%s|%d|%d|%d|%d|%d|%d|%d", AwMyName().c_str(), g_aw.score, AwScoreNow(), g_aw.myLives, g_aw.myOut ? 1 : 0, g_aw.myFinishMs, g_aw.kills, g_aw.inBox ? 1 : 0);
    if (force || (g_aw.stateSent != key && now - g_aw.stateAt >= 250) || now - g_aw.stateAt >= 2000) {
        g_aw.stateSent = key; g_aw.stateAt = now;
        AwSend("aws", std::string(key) + "|" + std::to_string(std::max(0, g_aw.myTime)));
        std::vector<DmScore> sc = DmScores();
        if (!sc.empty()) g_awScores = sc;
    }
    if (g_coop.kind == 4 && LO().raceProgress && now - g_aw.startAt > 500) {
        int sc = AwScoreNow();
        if (sc != g_aw.scoreSent || g_aw.myFinishMs != g_aw.finSent) { g_aw.scoreSent = sc; g_aw.finSent = g_aw.myFinishMs; LO().raceProgress(sc, g_aw.myFinishMs); }
    }
}
static int AwOnlinePos() {   // my position in the server's standings (1 first; 0 not known)
    for (size_t i = 0; i < g_awScores.size(); ++i) if (g_awScores[i].me) return (int)i + 1;
    return 0;
}
// Wreck It online: 30 s for the rest once someone has finished, 4 s once everyone has
static void AwRaceEndCheck() {
    bool any = g_aw.myPlace != 0, all = g_aw.myPlace != 0;
    for (auto &b : g_aw.botList) { if (b.finished) any = true; else if (!b.out) all = false; }
    if (all) g_aw.endAt = std::min(g_aw.endAt, Now() + 4000);
    else if (any) g_aw.endAt = std::min(g_aw.endAt, Now() + 30000);
}
// who wrecked you: the player whose car (or who) last damaged yours, or killed you
static std::string AwWreckedBy() {
    int me = Me(), src = Dead(me) ? N<int>(N_GET_PED_SOURCE_OF_DEATH, me) : 0;
    for (auto &b : g_aw.botList) {
        if (!AwRemote(b) || b.team == 1) continue;
        if (src && (src == b.ped || src == b.veh)) return b.name;
        if (Exists(g_aw.myVeh) && ((Exists(b.veh) && NB(N<int>(N_HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY, g_aw.myVeh, b.veh, 1))) || (Exists(b.ped) && NB(N<int>(N_HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY, g_aw.myVeh, b.ped, 1))))) return b.name;
    }
    if (!g_aw.hitBy.empty() && Now() - g_aw.hitAt < 6000) return g_aw.hitBy;   // a turret in the box
    if (LO().lastVehicleAttacker) {   // a player's weapons (LocalOnline's vehicle damage sync, API v14)
        unsigned id = LO().lastVehicleAttacker(6000);
        if (id) for (auto &b : g_aw.botList) if (AwRemote(b) && b.netId == id && b.team != 1) return b.name;
    }
    return "";
}

// ---- traps
static void AwTrapMake(AwTrap &t);
static void AwTrapPlace(AwTrap &t) {
    // on the floor, clear of the others and of your car; never on the mode's own places (its bases, tag zone, pit stop,
    // goals), whatever else has to give: with eleven traps the spacing often can't be had, and until 2026-11-13 the last
    // ones then went anywhere (a mine on the tag zone)
    for (int tries = 0; tries < 40; ++tries) {
        float h = 0.f; Vec3 p = AwSpawnPoint(h);
        bool ok = !Exists(g_aw.myVeh) || Dist(p, Pos(g_aw.myVeh)) > 15.f;
        for (auto &o : g_aw.trapList) if (&o != &t && o.obj && Dist(p, o.p) < 12.f) ok = false;
        bool clear = true;
        if (g_aw.mode == AWM_FLAGWAR && (Dist(p, g_aw.myBase) < 12.f || Dist(p, g_aw.botBase) < 12.f)) clear = false;
        if (g_aw.mode == AWM_TAGTEAM && Dist(p, g_aw.tagZone) < 12.f) clear = false;
        if (g_aw.mode == AWM_WRECKIT && Dist(p, g_aw.pit) < 10.f) clear = false;
        if (g_aw.mode == AWM_BOMBBALL && (Dist(p, g_aw.goalMine) < 12.f || Dist(p, g_aw.goalBots) < 12.f)) clear = false;
        if (!(clear && (ok || tries >= 19)) && tries < 39) continue;
        t.p = V3(p.x, p.y, p.z - 1.f); t.h = (float)Rand(360);
        break;
    }
    AwTrapMake(t);
}
static void AwTrapMake(AwTrap &t) {   // the trap's prop where it was placed (online: where the host placed it)
    uint32_t m = Joaat(AW_TRAP_MODELS[t.kind][std::max(0, std::min(2, g_aw.theme))]);
    if (!LoadModel(m)) { m = Joaat(AW_TRAP_MODELS[t.kind][0]); if (!LoadModel(m)) return; }
    t.obj = N<int>(N_CREATE_OBJECT, m, t.p.x, t.p.y, t.p.z, 0, 0, 0);
    N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m);
    if (!Exists(t.obj)) { t.obj = 0; return; }
    N(N_SET_ENTITY_HEADING, t.obj, t.h);
    N(N_FREEZE_ENTITY_POSITION, t.obj, 1);
    t.nextAt = Now() + 2000 + Rand(4000);
}
static void AwTrapsSpawn() {
    g_aw.trapList.clear();
    if (!g_aw.traps) return;   // (online: the host's, sent to the others)
    for (int k = 0; k < AWT_COUNT; ++k) for (int i = 0; i < AW_TRAP_COUNT[k]; ++i) { AwTrap t; t.kind = k; g_aw.trapList.push_back(t); }
    for (auto &t : g_aw.trapList) {
        AwTrapPlace(t);
        if (!g_aw.solo) { t.h = (float)(((int)(&t - g_aw.trapList.data()) * 67) % 360); if (Exists(t.obj)) N(N_SET_ENTITY_HEADING, t.obj, t.h); }   // online: a heading every game can work out
    }
}
static void AwTrapsClear() {
    for (auto &t : g_aw.trapList) { if (t.fire) N(N_REMOVE_SCRIPT_FIRE, t.fire); if (Exists(t.obj)) DeleteEntity(t.obj); }
    g_aw.trapList.clear();
}
static void AwTrapsTick() {
    std::vector<int> cars;
    if (Exists(g_aw.myVeh)) cars.push_back(g_aw.myVeh);
    for (auto &b : g_aw.botList) if (!AwRemote(b) && Exists(b.veh)) cars.push_back(b.veh);   // another player's car: its own game's traps
    for (auto &t : g_aw.trapList) {
        if (!Exists(t.obj)) { if (t.kind == AWT_MINE && t.nextAt && Now() >= t.nextAt) { if (g_aw.solo) AwTrapPlace(t); else AwTrapMake(t); } continue; }   // online: back on the same spot
        int hit = 0;
        for (int v : cars) {
            Vec3 c = Pos(v);
            if (std::hypot(c.x - t.p.x, c.y - t.p.y) < AW_TRAP_RADIUS[t.kind] && std::fabs(c.z - t.p.z) < 2.5f) { hit = v; break; }
        }
        if (t.kind == AWT_FLIPPER) {   // launches whatever drives onto it, then resets
            if (t.launched && Now() < t.until - 400 && Exists(t.launched)) {   // keep pushing for 200 ms: one frame can be eaten by the physics
                Vec3 vel = N<Vec3>(N_GET_ENTITY_VELOCITY, t.launched);
                if (vel.z < 12.f) N(N_SET_ENTITY_VELOCITY, t.launched, vel.x, vel.y, 13.f);
                N(N_APPLY_FORCE_TO_ENTITY, t.launched, 5, 0.f, 0.f, 0.f, 0.f, 3.f, 0.f, 0, 1, 1, 1, 0, 1);   // and a roll
            }
            if (t.until && Now() > t.until) { t.until = 0; t.launched = 0; }
            bool forced = Now() < t.forcedUntil;   // set off from the box: whatever is within 7 m, at once
            if (forced && !hit) for (int v : cars) { Vec3 c = Pos(v); if (std::hypot(c.x - t.p.x, c.y - t.p.y) < 7.f && std::fabs(c.z - t.p.z) < 3.f) { hit = v; break; } }
            if (hit && (Now() >= t.nextAt || forced)) {   // (tilting the frozen plate pushed cars through the floor: the launch alone)
                t.forcedUntil = 0;
                t.launched = hit;
                t.until = Now() + 600; t.nextAt = Now() + 4000;
                Log("trap: flipper launched %s", hit == g_aw.myVeh ? "you" : "a bot");
            }
        } else if (t.kind == AWT_FIRE) {   // 4 s quiet, then 3 s of fire (a warning glow first)
            if (!g_aw.solo) {   // online: the same 7 s cycle on every game, counted from the event's start
                int ph = (((Now() - g_aw.startAt - 700 * (int)(&t - g_aw.trapList.data())) % 7000) + 7000) % 7000;
                bool burning = ph >= 4000 || Now() < t.forcedUntil;
                if (!burning && ph >= 2800) N(N_DRAW_MARKER, 25, t.p.x, t.p.y, t.p.z + 0.15f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 5.f, 5.f, 1.f, 255, 90, 0, 140, 0, 0, 2, 0, 0, 0, 0);
                if (burning && !t.fire) t.fire = N<int>(N_START_SCRIPT_FIRE, t.p.x, t.p.y, t.p.z + 0.2f, 6, 0);
                if (!burning && t.fire) { N(N_REMOVE_SCRIPT_FIRE, t.fire); t.fire = 0; }
                if (burning && hit) N(N_SET_ENTITY_HEALTH, hit, std::max(1, N<int>(N_GET_ENTITY_HEALTH, hit) - 4));
                continue;
            }
            if (!t.until && Now() >= t.nextAt - 1200 && Now() < t.nextAt)
                N(N_DRAW_MARKER, 25, t.p.x, t.p.y, t.p.z + 0.15f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 5.f, 5.f, 1.f, 255, 90, 0, 140, 0, 0, 2, 0, 0, 0, 0);
            if (!t.until && Now() >= t.nextAt) { t.fire = N<int>(N_START_SCRIPT_FIRE, t.p.x, t.p.y, t.p.z + 0.2f, 6, 0); t.until = Now() + 3000; }
            if (t.until && hit && !t.launched) { t.launched = 1; Log("trap: fire pit caught %s", hit == g_aw.myVeh ? "you" : "a bot"); }
            if (t.until && Now() >= t.until) { if (t.fire) N(N_REMOVE_SCRIPT_FIRE, t.fire); t.fire = 0; t.until = 0; t.launched = 0; t.nextAt = Now() + 4000 + Rand(2000); }
            if (t.until && hit) N(N_SET_ENTITY_HEALTH, hit, std::max(1, N<int>(N_GET_ENTITY_HEALTH, hit) - 4));   // sitting in it hurts
        } else if (t.kind == AWT_MINE) {   // goes off under a car, comes back elsewhere 20 s later
            if (hit && Now() >= t.nextAt) {
                N(N_ADD_EXPLOSION, t.p.x, t.p.y, t.p.z + 0.3f, 4, 0.4f, 1, 0, 1.f, 0);   // 40%: armoured arena cars take a couple
                Log("trap: mine under %s", hit == g_aw.myVeh ? "you" : "a bot");
                DeleteEntity(t.obj);
                t.nextAt = t.once ? 0 : Now() + 20000;
                if (!g_aw.solo) AwSend("awe", "m|" + std::to_string((int)(&t - g_aw.trapList.data())) + "|" + AwPt(t.p));   // gone on everyone's game
            }
        } else if (t.kind == AWT_SPIKES && hit) {   // tyres out
            if (t.launched != hit) {   // once per car: arena cars come with bulletproof tyres, so let them burst first
                t.launched = hit;
                N(N_SET_VEHICLE_TYRES_CAN_BURST, hit, 1);
                for (int w : {0, 1, 4, 5}) N(N_SET_VEHICLE_TYRE_BURST, hit, w, 0, 1000.f);
                Log("trap: spikes under %s (tyre burst %d)", hit == g_aw.myVeh ? "you" : "a bot", (int)NB(N<int>(N_IS_VEHICLE_TYRE_BURST, hit, 0, 0)));
            }
        }
    }
}

// a trap set off from the box's Trap Cam (here, or on another player's game: "awe T"): a flipper throws whatever is
// within 7 m, a fire pit burns for 3 s, a mine goes off (each game's explosion damages its own car only: the other
// players' cars are puppets)
static void AwTrapSetOff(int i) {
    if (i < 0 || i >= (int)g_aw.trapList.size()) return;
    AwTrap &t = g_aw.trapList[(size_t)i];
    if (!Exists(t.obj)) return;
    if (t.kind == AWT_FLIPPER) t.forcedUntil = Now() + 1500;
    else if (t.kind == AWT_FIRE) { t.forcedUntil = Now() + 3000; if (g_aw.solo && !t.until) t.nextAt = Now(); }
    else if (t.kind == AWT_MINE) {
        N(N_ADD_EXPLOSION, t.p.x, t.p.y, t.p.z + 0.3f, 4, 0.4f, 1, 0, 1.f, 0);
        DeleteEntity(t.obj); t.obj = 0; t.nextAt = t.once ? 0 : Now() + 20000;
    }
}
// the trap another game means: by its place when given (the mines RC Banditos drop are not at the same number on every
// game), else by its number
static int AwTrapAt(int i, const std::string &pt) {
    Vec3 p;
    if (!pt.empty() && AwPtOf(pt, p)) {
        int best = -1; float bd = 1.5f;
        for (size_t k = 0; k < g_aw.trapList.size(); ++k) { float d = Dist(g_aw.trapList[k].p, p); if (d < bd) { bd = d; best = (int)k; } }
        if (best >= 0) return best;
    }
    return i >= 0 && i < (int)g_aw.trapList.size() ? i : -1;
}

// ---- Flag War
static void AwFlagReset() {   // the flag goes back out, near the middle
    float h = 0.f;
    g_aw.flag = AwSpawnPoint(h);
    for (int i = 0; i < 10 && (Dist(g_aw.flag, g_aw.myBase) < 25.f || Dist(g_aw.flag, g_aw.botBase) < 25.f); ++i) g_aw.flag = AwSpawnPoint(h);
    g_aw.flagCarrier = -2;
    for (auto &b : g_aw.botList) b.retaskAt = 0;
}
static void AwFlagSetup() {
    float h = 0.f;   // the two bases: the farthest-apart pair of 25 points on the floor
    std::vector<Vec3> pts;
    for (int i = 0; i < 25; ++i) pts.push_back(AwSpawnPoint(h));
    g_aw.myBase = pts[0]; g_aw.botBase = pts[1];
    for (size_t i = 0; i < pts.size(); ++i)
        for (size_t j = i + 1; j < pts.size(); ++j)
            if (Dist(pts[i], pts[j]) > Dist(g_aw.myBase, g_aw.botBase)) { g_aw.myBase = pts[i]; g_aw.botBase = pts[j]; }
    g_aw.myBaseBlip = CoordBlip(g_aw.myBase, 38, 3, "Your Base", false);
    g_aw.botBaseBlip = CoordBlip(g_aw.botBase, 38, 1, "Enemy Base", false);
    AwFlagReset();
}
static void AwFlagClear() { RemoveBlip(g_aw.flagBlip); RemoveBlip(g_aw.myBaseBlip); RemoveBlip(g_aw.botBaseBlip); }
static int AwCarrierVeh() { return g_aw.flagCarrier == -1 ? g_aw.myVeh : g_aw.flagCarrier >= 0 && g_aw.flagCarrier < (int)g_aw.botList.size() ? g_aw.botList[g_aw.flagCarrier].veh : 0; }
static void AwFlagTake(int who) {
    g_aw.flagCarrier = who; g_aw.lastSteal = Now();
    if (who == -1) { Notify("~b~You have the flag!~s~ Drive it to your base."); Sound("CHECKPOINT_NORMAL", "HUD_MINI_GAME_SOUNDSET"); }
    else if (who >= 0 && who < (int)g_aw.botList.size() && AwRemote(g_aw.botList[(size_t)who])) {
        const AwBot &c = g_aw.botList[(size_t)who];
        Notify(c.team == 1 ? "~b~" + c.name + "~s~ has the flag. Keep the others off them." : "~r~" + c.name + "~s~ has the flag. Ram them to steal it.");
    } else Notify("~r~A bot has the flag.~s~ Ram it to steal it back.");
    for (auto &b : g_aw.botList) b.retaskAt = 0;
}
static void AwFlagCaptured(bool mine) {   // a capture: the point, and a moment before the next flag
    if (mine) { ++g_aw.score; Shard("~b~FLAG CAPTURED", std::to_string(g_aw.score) + " - " + std::to_string(g_aw.botScore)); Sound("CHECKPOINT_PERFECT", "HUD_MINI_GAME_SOUNDSET"); }
    else { ++g_aw.botScore; Shard(g_aw.solo ? "~r~THE BOTS SCORED" : "~r~THEY SCORED", std::to_string(g_aw.score) + " - " + std::to_string(g_aw.botScore)); }
    g_aw.flagCarrier = -2; g_aw.flag = V3(0, 0, -100); g_aw.flagAt = Now() + 3000;
    RemoveBlip(g_aw.flagBlip);
}
static void AwFlagTick() {
    bool on = !g_aw.solo;
    if (g_aw.flagCarrier == -3) return;
    if (g_aw.flagAt && Now() < g_aw.flagAt) return;   // after a capture, a moment before the next flag
    if (g_aw.flagAt) {   // the next flag: online the host puts it out and says where
        g_aw.flagAt = 0;
        if (on && !g_aw.host) { g_aw.flagCarrier = -3; return; }
        AwFlagReset();
        if (on) AwClaim('g', "", g_aw.flag, 0);
    }
    for (Vec3 b : {g_aw.myBase, g_aw.botBase}) {
        bool mine = b.x == g_aw.myBase.x && b.y == g_aw.myBase.y;
        N(N_DRAW_MARKER, 1, b.x, b.y, b.z - 1.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 12.f, 12.f, 1.2f, mine ? 60 : 230, mine ? 140 : 40, mine ? 255 : 40, 120, 0, 0, 2, 0, 0, 0, 0);
    }
    int cv = AwCarrierVeh();
    bool theirs = on && g_aw.flagCarrier >= 0;   // carried by another player: its own game says when it drops or scores
    if (g_aw.flagCarrier >= -1 && !theirs && (!Exists(cv) || Dead(cv))) {   // the carrier got wrecked: the flag drops where it was
        if (Exists(cv)) g_aw.flag = Pos(cv);
        g_aw.flagCarrier = -2; cv = 0;
        for (auto &b : g_aw.botList) b.retaskAt = 0;
        if (on) AwClaim('g', "", g_aw.flag, 0);
    }
    if (g_aw.flagCarrier >= -1) {   // where it drops if the carrier is wrecked
        if (Exists(cv)) g_aw.flag = Pos(cv);
        else if (theirs && Exists(g_aw.botList[(size_t)g_aw.flagCarrier].ped)) g_aw.flag = Pos(g_aw.botList[(size_t)g_aw.flagCarrier].ped);
    }
    bool friendly = g_aw.flagCarrier == -1 || (g_aw.flagCarrier >= 0 && g_aw.botList[(size_t)g_aw.flagCarrier].team == 1);
    Vec3 fp = g_aw.flag;
    N(N_DRAW_MARKER, 4, fp.x, fp.y, fp.z + (g_aw.flagCarrier == -2 ? 1.2f : 2.6f), 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 2.f, 2.f, 2.f, 255, 255, 255, 230, 1, 1, 2, 0, 0, 0, 0);
    RemoveBlip(g_aw.flagBlip);
    g_aw.flagBlip = CoordBlip(fp, 38, g_aw.flagCarrier == -2 ? 5 : friendly ? 3 : 1, "Flag", false);
    auto close = [](int v, Vec3 p, float r) { if (!Exists(v)) return false; Vec3 c = Pos(v); return std::hypot(c.x - p.x, c.y - p.y) < r && std::fabs(c.z - p.z) < 4.f; };
    if (g_aw.flagCarrier == -2) {   // on the ground: first to drive over it takes it
        if (close(g_aw.myVeh, g_aw.flag, 4.5f)) { AwFlagTake(-1); if (on) AwClaim('t', AwMyName(), g_aw.flag, 0); }
        else if (!on) for (int i = 0; i < (int)g_aw.botList.size(); ++i) if (close(g_aw.botList[i].veh, g_aw.flag, 4.5f)) { AwFlagTake(i); break; }
        return;
    }
    if (Now() - g_aw.lastSteal > 2000) {   // ram the carrier to steal it
        if (g_aw.flagCarrier >= 0 && !friendly && Exists(g_aw.myVeh) && Exists(cv) &&
            (NB(N<int>(N_IS_ENTITY_TOUCHING_ENTITY, cv, g_aw.myVeh)) || (on && Dist(Pos(cv), Pos(g_aw.myVeh)) < 3.2f))) {
            AwFlagTake(-1);
            if (on) AwClaim('t', AwMyName(), g_aw.flag, 0);
            return;
        }
        if (g_aw.flagCarrier == -1 && !on)
            for (int i = 0; i < (int)g_aw.botList.size(); ++i)
                if (Exists(g_aw.botList[i].veh) && NB(N<int>(N_IS_ENTITY_TOUCHING_ENTITY, cv, g_aw.botList[i].veh))) { AwFlagTake(i); return; }
    }
    bool mineHome = g_aw.flagCarrier == -1 && close(cv, g_aw.myBase, 6.f), botHome = !on && g_aw.flagCarrier >= 0 && close(cv, g_aw.botBase, 6.f);
    if (mineHome || botHome) {   // captured
        if (on) AwClaim('c', AwMyName(), g_aw.flag, 0);
        AwFlagCaptured(mineHome);
    }
}

// ---- Wreck It: the race
static void AwCpClear();
static float AwRaceProgress(int passed, int veh) { return passed * 1000.f - (Exists(veh) ? std::min(999.f, Dist(Pos(veh), AwTrackAt(passed + 1))) : 999.f); }
static int AwRacePlace() {
    int place = 1;
    float mine = AwRaceProgress(g_aw.score, g_aw.myVeh);
    for (auto &b : g_aw.botList) if (b.finished || (!g_aw.myPlace && AwRaceProgress(b.cp, b.veh) > mine)) ++place;
    return g_aw.myPlace ? g_aw.myPlace : std::min(place, 1 + (int)g_aw.botList.size());
}
static void AwWreckItTick() {
    int n = (int)g_aw.cps.size();
    if (n < 2) return;
    int total = n * g_aw.laps;
    for (auto &b : g_aw.botList) {   // the bots' checkpoints
        if (b.out || b.finished || AwRemote(b) || !Exists(b.veh)) continue;   // another player: its own game counts its checkpoints
        Vec3 c = AwTrackAt(b.cp + 1), p = Pos(b.veh);
        if (!b.cpAt) b.cpAt = Now();
        if (Now() - b.cpAt > 20000) {   // stuck somewhere on the way: on to its checkpoint, facing the next one
            Vec3 nx = AwTrackAt(b.cp + 2);
            N(N_SET_ENTITY_COORDS, b.veh, c.x, c.y, c.z + 0.6f, 0, 0, 0, 0);
            N(N_SET_ENTITY_HEADING, b.veh, std::fmod(std::atan2(-(nx.x - c.x), nx.y - c.y) * 57.2958f + 360.f, 360.f));
            p = c;
        }
        if (std::hypot(p.x - c.x, p.y - c.y) < 11.f && std::fabs(p.z - c.z) < 8.f) {
            ++b.cp; b.retaskAt = 0; b.cpAt = Now();
            if (b.cp >= total) { b.finished = ++g_aw.finishedBots; Notify("~r~A bot finished~s~ (" + Ordinal(b.finished) + ")."); }
        }
    }
    // the pit stop: slow down in it and the car is repaired
    Vec3 pp = g_aw.pit;
    N(N_DRAW_MARKER, 1, pp.x, pp.y, pp.z - 1.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 9.f, 9.f, 1.f, 60, 220, 90, 110, 0, 0, 2, 0, 0, 0, 0);
    if (Exists(g_aw.myVeh) && Dist(Pos(g_aw.myVeh), pp) < 5.f && N<float>(N_GET_ENTITY_SPEED, g_aw.myVeh) < 12.f && Now() > g_aw.pitAt) {
        N(N_SET_VEHICLE_FIXED, g_aw.myVeh); g_aw.pitAt = Now() + 10000;
        Notify("~g~Pit stop:~s~ repaired."); Sound("PURCHASE", "HUD_LIQUOR_STORE_SOUNDSET");
    }
    if (g_aw.myPlace) return;
    Vec3 c = AwTrackAt(g_aw.score + 1), nx = AwTrackAt(g_aw.score + 2);
    bool last = g_aw.score + 1 >= total;
    if (!g_aw.cpHandle) {
        g_aw.cpHandle = N<int>(N_CREATE_CHECKPOINT, last ? 4 : 1, c.x, c.y, c.z - 1.f, nx.x, nx.y, nx.z, 10.f, 255, 140, 0, 170, 0);
        N(N_SET_CHECKPOINT_CYLINDER_HEIGHT, g_aw.cpHandle, 8.f, 8.f, 10.f);
        g_aw.cpBlip = CoordBlip(c, 1, 47, "Checkpoint", false);
    }
    Vec3 mp = Pos(Me());
    if (std::hypot(mp.x - c.x, mp.y - c.y) < 10.f && std::fabs(mp.z - c.z) < 8.f) {
        ++g_aw.score; AwCpClear();
        Sound("CHECKPOINT_NORMAL", "HUD_MINI_GAME_SOUNDSET");
        if (g_aw.score >= total) {
            g_aw.myPlace = g_aw.finishedBots + 1;
            g_aw.myFinishMs = std::max(1, Now() - g_aw.startAt);
            Shard("~y~" + Ordinal(g_aw.myPlace), "Wreck It");
            if (g_aw.solo) g_aw.endAt = std::min(g_aw.endAt, Now() + 4000);
            else AwRaceEndCheck();
        }
    }
}
static void AwWreckItSetup() {   // the track: the checkpoints in a loop around their middle; the pit stop beside the start
    Vec3 m{};
    for (auto &c : g_aw.cps) { m.x += c.x; m.y += c.y; }
    m.x /= std::max<size_t>(1, g_aw.cps.size()); m.y /= std::max<size_t>(1, g_aw.cps.size());
    std::sort(g_aw.cps.begin(), g_aw.cps.end(), [m](const Vec3 &a, const Vec3 &b) { return std::atan2(a.y - m.y, a.x - m.x) < std::atan2(b.y - m.y, b.x - m.x); });
    g_aw.pit = AwTrackAt(0);
    float best = 1e9f, h = 0.f;
    for (int i = 0; i < 20; ++i) {
        Vec3 p = AwSpawnPoint(h);
        float closest = 1e9f;
        for (auto &c : g_aw.cps) closest = std::min(closest, Dist(p, c));
        if (closest > 9.f && Dist(p, AwTrackAt(0)) < best) { best = Dist(p, AwTrackAt(0)); g_aw.pit = p; }
    }
    g_aw.myBaseBlip = CoordBlip(g_aw.pit, 446, 2, "Pit Stop", false);   // removed with the bases' blips
}

// ---- Tag Team: you, a partner and the box
static void AwBoxCam(bool on) {
    if (on && !g_aw.boxCam) {
        g_aw.boxCam = N<int>(N_CREATE_CAM_WITH_PARAMS, "DEFAULT_SCRIPTED_CAMERA", AW_CENTRE.x, AW_CENTRE.y - 55.f, g_aw.floorZ + 45.f, -38.f, 0.f, 0.f, 55.f, 1, 2);
        N(N_RENDER_SCRIPT_CAMS, 1, 1, 800, 1, 0, 0);
    } else if (!on && g_aw.boxCam) {
        N(N_RENDER_SCRIPT_CAMS, 0, 1, 600, 1, 0, 0);
        N(N_DESTROY_CAM, g_aw.boxCam, 0); g_aw.boxCam = 0;
        g_aw.trapCam = -1;
    }
}
// The box's Trap Cam (2026-11-13), after Online's spectator box: from the box (tagged out in Tag Team, or out of the
// event between players) LEFT / RIGHT look down on the arena's traps one by one, SPACE sets the one in view off (6 s
// between uses), DOWN goes back to the box's view. Spikes have nothing to set off. Between players everyone's game is
// told ("awe T|trap|name") and applies it to its own car.
static const char *const AW_TRAP_NAMES[AWT_COUNT] = {"Flipper", "Fire pit", "Mine", "Spikes"};
static void AwWheelSpin(int forced);
static void AwTrapCamSet(int i) {
    g_aw.trapCam = i >= 0 && i < (int)g_aw.trapList.size() ? i : -1;
    if (!g_aw.boxCam) return;
    if (g_aw.trapCam < 0) {
        N(N_SET_CAM_COORD, g_aw.boxCam, AW_CENTRE.x, AW_CENTRE.y - 55.f, g_aw.floorZ + 45.f);
        N(N_POINT_CAM_AT_COORD, g_aw.boxCam, AW_CENTRE.x, AW_CENTRE.y, g_aw.floorZ);
    } else {
        const AwTrap &t = g_aw.trapList[(size_t)g_aw.trapCam];
        N(N_SET_CAM_COORD, g_aw.boxCam, t.p.x, t.p.y - 11.f, t.p.z + 9.f);
        N(N_POINT_CAM_AT_COORD, g_aw.boxCam, t.p.x, t.p.y, t.p.z);
    }
}
static void AwTrapCamFire() {
    if (g_aw.trapCam < 0 || g_aw.trapCam >= (int)g_aw.trapList.size() || Now() < g_aw.trapCamAt) return;
    const AwTrap &t = g_aw.trapList[(size_t)g_aw.trapCam];
    if (!Exists(t.obj) || t.kind == AWT_SPIKES) return;
    Log("trap cam: %s %d set off", AW_TRAP_NAMES[t.kind], g_aw.trapCam);
    AwTrapSetOff(g_aw.trapCam);
    g_aw.trapCamAt = Now() + 6000;
    Sound("Kill_List_Score", "DLC_AW_Frontend_Sounds");
    AwSend("awe", "T|" + std::to_string(g_aw.trapCam) + "|" + AwMyName() + "|" + AwPt(t.p));
}
static void AwTrapCamTick() {
    if (!g_aw.inBox || !g_aw.boxCam || g_aw.gadget || g_aw.wheelUntil) return;
    std::vector<int> usable;
    for (size_t i = 0; i < g_aw.trapList.size(); ++i) if (g_aw.trapList[i].kind != AWT_SPIKES && !(g_aw.trapList[i].once && !Exists(g_aw.trapList[i].obj))) usable.push_back((int)i);
    int step = usable.empty() ? 0 : JustPressed(175) ? 1 : JustPressed(174) ? -1 : 0;
    if (step) {
        auto it = std::find(usable.begin(), usable.end(), g_aw.trapCam);
        int n = (int)usable.size(), k = it == usable.end() ? (step > 0 ? 0 : n - 1) : ((int)(it - usable.begin()) + step + n) % n;
        AwTrapCamSet(usable[(size_t)k]);
        Sound("NAV_LEFT_RIGHT", "HUD_FRONTEND_DEFAULT_SOUNDSET");
    }
    if (g_aw.trapCam < 0) {   // the box's own view: the Trap Cam, and the Arena War Wheel
        std::vector<std::pair<int, std::string>> keys = {{22, std::string("Spin the Arena War Wheel (") + (g_aw.wheelSpins ? "$5,000" : "free") + ")"}};
        if (!usable.empty()) { keys.push_back({175, "Trap Cam"}); keys.push_back({174, ""}); }
        Buttons(keys);
        if (JustPressed(22)) AwWheelSpin(-1);
        return;
    }
    if (g_aw.trapCam >= (int)g_aw.trapList.size()) { AwTrapCamSet(-1); return; }
    if (JustPressed(173)) { AwTrapCamSet(-1); return; }
    const AwTrap &t = g_aw.trapList[(size_t)g_aw.trapCam];
    bool there = Exists(t.obj);
    int left = (g_aw.trapCamAt - Now() + 999) / 1000;
    if (there) N(N_DRAW_MARKER, 0, t.p.x, t.p.y, t.p.z + 3.2f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.4f, 1.4f, 1.4f, 255, 140, 0, 200, 1, 0, 2, 0, 0, 0, 0);
    RaceBar(0, "TRAP CAM", AW_TRAP_NAMES[t.kind]);
    RaceBar(1, "STATUS", !there ? "GONE" : left > 0 ? "00:" + std::string(left < 10 ? "0" : "") + std::to_string(left) : "~g~READY");
    std::vector<std::pair<int, std::string>> keys = {{173, "Back"}, {175, "Next Trap"}, {174, ""}};
    if (there && left <= 0) keys.push_back({22, "Set Off"});
    Buttons(keys);
    if (there && left <= 0 && JustPressed(22)) AwTrapCamFire();
}

// ---- the box's Arena War Wheel and its gadgets (2026-11-13), after Online's Spectator Box: from the box SPACE spins the
// wheel (the first spin of an event free, then $5,000) for cash, RP, Arena Points, or a turn in the arena with an RC
// Bandito (60 s, three mines dropped behind it), a Battle Drone (45 s, an EMP pulse that stalls the cars within 10 m
// for 3 s) or a turret (30 s, four posts around the arena). The numbers are ours. Between players: the RC Bandito is the
// car LocalOnline shows for you; its mines ("awe M"), the drone's place ("awe D", four a second) and pulse ("awe E") and
// the turret's hits on a player's car ("awe S": that player's own game takes the damage) are told to everyone.
enum { AWG_NONE, AWG_RC, AWG_DRONE, AWG_TURRET };
static const char *const AW_GADGET_NAMES[] = {"", "RC Bandito", "Battle Drone", "Turret"};
static const char *const AW_WHEEL_NAMES[] = {"GTA$", "RP", "Arena Points", "RC Bandito", "Battle Drone", "Turret", "Arena War Tee"};
// Online's own wheel, the HUD form of its SPIN_THE_WHEEL movie (2026-11-15; Arena War's spectator wheel). Methods, from
// the movie's code: SET_WHEEL_STYLE(type: 0 HUD / 1 tabletop, segments, spectator), SET_SEGMENT(index, type, value) with
// types 0 blank, 1 power-up, 2 cash, 3 RP, 4 AP, 5 free spin, 6 random, SPIN_WHEEL(target, full turns, seconds, win pause
// in seconds), SET_LABEL_TEXT(text, red). Eight segments clockwise from the top; the prize is drawn by the old weights and
// lands on a segment that shows it. The power-ups all show a star: the gadget is named under the wheel.
struct AwSeg { int type, value, prize; };   // prize: 0 cash, 1 RP, 2 AP, 3 RC Bandito, 4 drone, 5 turret, 6 a tee
// (segment 6, the movie's "random" type, is the clothing prize since 2026-11-15: until then a spare power-up star)
static const AwSeg AW_SEGS[8] = {{1, 0, 3}, {2, 2500, 0}, {1, 0, 4}, {3, 1000, 1}, {1, 0, 5}, {4, 25, 2}, {6, 0, 6}, {2, 10000, 0}};
// ---- the wheel's clothing prizes (2026-11-15): Arena War's own printed tees, the 18 designs of its DLC tee
// (mpchristmas2018 shop metas: DLC_MP_ARENA_M_JBIB_1_2..19 / DLC_MP_ARENA_F_JBIB_1_2..19, labels CLO_AWM_U_1_n /
// CLO_AWF_U_1_n, all CU_ARENA_CLOTHES). One you have not won yet, put on at once and kept per character (custom store
// "arena_tees", a bit per design); the wardrobe wears them again ("Arena Tees"). The tee's top is found by its name
// hash among the ped's tops (its index depends on the DLCs installed); the shop's forced arms / undershirt come with it.
static const int AW_TEE_FIRST = 2, AW_TEE_N = 18;
static int AwTeesWon() { return AcidGet("arena_tees"); }
static bool AwTeeFemale() { return !NB(N<int>(N_IS_PED_MALE, Me())); }
static int AwTeeDrawable() {   // the tee's top among the player's tops (-1: not in this game)
    static int cache[2] = {-2, -2};
    int me = Me(), g = AwTeeFemale() ? 1 : 0;
    if (cache[g] != -2) return cache[g];
    uint32_t want = Joaat(g ? "DLC_MP_ARENA_F_JBIB_1_2" : "DLC_MP_ARENA_M_JBIB_1_2");
    int n = N<int>(N_GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS, me, 11);
    cache[g] = -1;
    for (int d = n - 1; d >= 0; --d) if ((uint32_t)N<int>(N_GET_HASH_NAME_FOR_COMPONENT, me, 11, d, AW_TEE_FIRST) == want) { cache[g] = d; break; }
    Log("arena tees: the tee is top %d of %d (%s)", cache[g], n, g ? "female" : "male");
    return cache[g];
}
static std::string AwTeeName(int k) {
    char l[24]; std::snprintf(l, sizeof l, "CLO_AW%c_U_1_%d", AwTeeFemale() ? 'F' : 'M', AW_TEE_FIRST + k);
    std::string t = Label(l);
    return t.empty() ? "Arena War Tee " + std::to_string(k + 1) : t;
}
static bool AwTeeWear(int k) {
    int d = AwTeeDrawable(), me = Me();
    if (d < 0 || k < 0 || k >= AW_TEE_N) return false;
    bool f = AwTeeFemale();
    N(N_SET_PED_COMPONENT_VARIATION, me, 11, d, AW_TEE_FIRST + k, 0);
    N(N_SET_PED_COMPONENT_VARIATION, me, 3, f ? 14 : 0, 0, 0);    // the shop's forced arms
    int u = f ? 32 : 240;                                          // and undershirt (none)
    if (u >= N<int>(N_GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS, me, 8)) u = f ? 14 : 15;
    N(N_SET_PED_COMPONENT_VARIATION, me, 8, u, 0, 0);
    return true;
}
static int AwTeeDraw() {   // a design not won yet (-1: all of them, or no tee in this game)
    if (AwTeeDrawable() < 0) return -1;
    int won = AwTeesWon(), left[AW_TEE_N], n = 0;
    for (int k = 0; k < AW_TEE_N; ++k) if (!(won >> k & 1)) left[n++] = k;
    return n ? left[Rand(n)] : -1;
}
// ---- the Arena career (2026-11-15): a level from the Arena Points total, and Arena War's own outfits as its rewards
// (the mpchristmas2018 shop metas' outfits, lock CU_ARENA_CLOTHES: arena_outfits.h, tools/gen_arena_outfits.py). Online's
// own career levels and what they give are in its scripts, not in the game's data: these levels are ours. A set of
// outfits (all the colours of one suit) comes with each reward level; the wardrobe wears them ("Arena Outfits").
#include "arena_outfits.h"
static int AwApGet();
static const int AW_AP_PER_LEVEL = 100;
struct AwReward { int level; const char *family; };
static const AwReward AW_REWARDS[] = {{2, "MORPH_B"}, {3, "ALIEN_A"}, {5, "SPACE_A"}, {7, "ALIEN_B"}, {9, "SPACE_B"},
                                      {12, "ALIEN_C"}, {15, "SPACE_C"}, {20, "CHARACTERS_A"}, {25, "EPSILON"}};
static int AwLevel(int ap) { return 1 + std::max(0, ap) / AW_AP_PER_LEVEL; }
static const AwOutfitDef *AwOutfits(int &n) {
    bool f = AwTeeFemale();
    n = f ? (int)(sizeof AW_OUTFITS_F / sizeof *AW_OUTFITS_F) : (int)(sizeof AW_OUTFITS_M / sizeof *AW_OUTFITS_M);
    return f ? AW_OUTFITS_F : AW_OUTFITS_M;
}
static int AwFamilyLevel(const char *fam) {   // the level that gives this suit (0: none)
    for (const auto &r : AW_REWARDS) if (!std::strcmp(r.family, fam)) return r.level;
    return 0;
}
static std::vector<int> AwOutfitsUnlocked() {   // the outfits of the reward levels reached, in the shop's order
    std::vector<int> v; int n; const AwOutfitDef *o = AwOutfits(n);
    int level = AwLevel(AwApGet());
    for (int i = 0; i < n; ++i) { int l = AwFamilyLevel(o[i].family); if (l && l <= level) v.push_back(i); }
    return v;
}
static std::string AwOutfitName(int i) {
    int n; const AwOutfitDef *o = AwOutfits(n);
    if (i < 0 || i >= n) return "";
    std::string t = Label(o[i].label);
    return t.empty() ? std::string(o[i].family) + " " + std::to_string(i) : t;
}
static std::string AwFamilyName(const char *fam) {   // a suit's name: its first outfit's, without the colour
    static const char *const COLOURS[] = {"&", "Black", "Blue", "Brown", "Gold", "Gray", "Green", "Grey", "Orange", "Pink", "Purple", "Red", "Silver", "White", "Yellow"};
    int n; const AwOutfitDef *o = AwOutfits(n);
    for (int i = 0; i < n; ++i) if (!std::strcmp(o[i].family, fam)) {
        std::string t = AwOutfitName(i);
        for (bool cut = true; cut;) {
            cut = false; size_t sp = t.find(' ');
            if (sp == std::string::npos) break;
            for (const char *c : COLOURS) if (t.compare(0, sp, c) == 0) { t.erase(0, sp + 1); cut = true; break; }
        }
        return t;
    }
    return fam;
}
static int AwFamilyCount(const char *fam) { int n, c = 0; const AwOutfitDef *o = AwOutfits(n); for (int i = 0; i < n; ++i) c += !std::strcmp(o[i].family, fam); return c; }
// an item's place among the player's drawables: "DLC_MP_ARENA_M_JBIB_5_3" is texture 3 of the drawable whose texture 0
// is "..._5_0" (cached); else every drawable and texture is searched
static bool AwItemFind(int kind, int slot, const char *name, int &d, int &t) {
    static std::map<std::string, std::pair<int, int>> cache;
    std::string key = std::to_string(kind) + ":" + std::to_string(slot) + ":" + name + (AwTeeFemale() ? "F" : "M");
    auto it = cache.find(key);
    if (it != cache.end()) { d = it->second.first; t = it->second.second; return d >= 0; }
    int me = Me(); uint32_t want = Joaat(name);
    auto nameOf = [&](int dd, int tt) -> uint32_t { return (uint32_t)(kind ? N<int>(N_GET_HASH_NAME_FOR_PROP, me, slot, dd, tt) : N<int>(N_GET_HASH_NAME_FOR_COMPONENT, me, slot, dd, tt)); };
    int nd = kind ? N<int>(N_GET_NUMBER_OF_PED_PROP_DRAWABLE_VARIATIONS, me, slot) : N<int>(N_GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS, me, slot);
    d = t = -1;
    std::string s = name; size_t u = s.rfind('_');
    if (u != std::string::npos) {
        int tex = std::atoi(s.c_str() + u + 1);
        uint32_t base0 = Joaat((s.substr(0, u) + "_0").c_str());
        for (int dd = nd - 1; dd >= 0 && d < 0; --dd) if (nameOf(dd, 0) == base0 && nameOf(dd, tex) == want) { d = dd; t = tex; }
    }
    for (int dd = nd - 1; dd >= 0 && d < 0; --dd) {
        int nt = kind ? N<int>(N_GET_NUMBER_OF_PED_PROP_TEXTURE_VARIATIONS, me, slot, dd) : N<int>(N_GET_NUMBER_OF_PED_TEXTURE_VARIATIONS, me, slot, dd);
        for (int tt = 0; tt < nt; ++tt) if (nameOf(dd, tt) == want) { d = dd; t = tt; break; }
    }
    if (d < 0) Log("arena outfits: %s not found (%s %d)", name, kind ? "prop" : "component", slot);
    cache[key] = {d, t};
    return d >= 0;
}
static bool AwOutfitWear(int i) {   // as the shop puts it on: its components and props; no hat or glasses of yours left
    int n; const AwOutfitDef *o = AwOutfits(n);
    if (i < 0 || i >= n) return false;
    int me = Me(); bool f = AwTeeFemale(), prop[9] = {}, ok = true;
    for (int k = 0; k < o[i].nParts; ++k) {
        const AwOutfitPart &q = o[i].parts[k];
        int d = q.value, t = 0;
        if (q.name && !AwItemFind(q.kind, q.slot, q.name, d, t)) { ok = false; continue; }
        if (q.kind) { N(N_SET_PED_PROP_INDEX, me, q.slot, d, t, 1, 0); prop[q.slot] = true; continue; }
        if (!q.name && d >= N<int>(N_GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS, me, q.slot)) d = q.slot == 8 ? (f ? 14 : 15) : 0;   // (an undershirt past this game's: none)
        N(N_SET_PED_COMPONENT_VARIATION, me, q.slot, d, t, 0);
    }
    for (int a : {0, 1}) if (!prop[a]) N(N_CLEAR_PED_PROP, me, a, 0);
    for (int c : {1, 7, 10}) {   // a mask, a chain or a decal it does not bring: none (else the last outfit's mask stayed on)
        bool set = false; for (int k = 0; k < o[i].nParts; ++k) set |= !o[i].parts[k].kind && o[i].parts[k].slot == c;
        if (!set) N(N_SET_PED_COMPONENT_VARIATION, me, c, 0, 0, 0);
    }
    return ok;
}
// after Arena Points were added: the level reached, told once (with the outfits it gives)
static void AwCareerCheck() {
    int lv = AwLevel(AwApGet()), was = AcidGet("arena_lvl");
    if (was <= 0) was = 1;
    if (lv <= was) { if (!AcidGet("arena_lvl")) AcidSet("arena_lvl", lv); return; }
    AcidSet("arena_lvl", lv);
    std::string got;
    for (const auto &r : AW_REWARDS) if (r.level > was && r.level <= lv) got += (got.empty() ? "" : ", ") + AwFamilyName(r.family) + " (" + std::to_string(AwFamilyCount(r.family)) + ")";
    Notify("~o~Arena Career:~s~ level " + std::to_string(lv) + (got.empty() ? "." : ". New outfits in your wardrobe: " + got + "."));
    Sound("RANK_UP", "HUD_AWARDS");
}
static std::string AwCareerLine() {   // the menu's line: the level, the points to the next one and the next reward
    int ap = AwApGet(), lv = AwLevel(ap);
    std::string s = std::to_string(ap) + " Arena Points, " + std::to_string(lv * AW_AP_PER_LEVEL - ap) + " to level " + std::to_string(lv + 1) + ".";
    for (const auto &r : AW_REWARDS) if (r.level > lv) { s += " Level " + std::to_string(r.level) + ": " + AwFamilyName(r.family) + " (" + std::to_string(AwFamilyCount(r.family)) + " colours)."; break; }
    int u = (int)AwOutfitsUnlocked().size(), n; AwOutfits(n);
    return s + " Outfits: " + std::to_string(u) + " of " + std::to_string(n) + ".";
}
static void AwWheelCall(const char *m) { N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, g_aw.wheelMovie, m); }
// ---- the wheel on the VIP box's podium (2026-11-15), as Online's Spectator Box has it: you are up at the podium, its
// screen shows the movie's tabletop form and you play anim@arena@prize_wheel@ male / female (enter, spin, spinning_idle while
// it turns, a win, exit_win) at the podium, the box's camera on you and the wheel; then back to the box's view. Without
// the VIP box (no interior, podium or screen) the wheel is the HUD form as before.
static bool LoadAnimDict(const char *d);
static void AwTrapCamSet(int i);
static bool AwVipLoad() {
    if (!NB(N<int>(N_IS_IPL_ACTIVE, "xs_arena_interior_vip"))) { N(N_REQUEST_IPL, "xs_arena_interior_vip"); g_vip.iplMine = true; }
    for (int k = 0; k < 40 && !g_vip.interior; ++k) {
        g_vip.interior = N<int>(N_GET_INTERIOR_AT_COORDS_WITH_TYPE, 2799.5f, -3930.5f, 182.2f, "xs_arena_vip");
        if (g_vip.interior) N(N_PIN_INTERIOR_IN_MEMORY, g_vip.interior); else Wait(50);
    }
    if (!g_vip.interior) { Log("arena vip: no interior"); return false; }
    for (int k = 0; k < 60 && !NB(N<int>(N_IS_INTERIOR_READY, g_vip.interior)); ++k) Wait(50);
    uint32_t m = Joaat("xs_prop_arena_roulette");
    if (!Exists(g_vip.obj)) {
        Vec3 w = N<Vec3>(N_GET_OFFSET_FROM_INTERIOR_IN_WORLD_COORDS, g_vip.interior, -3.54f, 0.19f, 1.24f);   // its place in the MLO
        for (int k = 0; k < 40 && !Exists(g_vip.obj); ++k) { g_vip.obj = N<int>(N_GET_CLOSEST_OBJECT_OF_TYPE, w.x, w.y, w.z, 6.f, m, 0, 0, 0); if (!Exists(g_vip.obj)) Wait(50); }
        if (!Exists(g_vip.obj)) { Log("arena vip: no podium"); return false; }
        g_vip.at = Pos(g_vip.obj); g_vip.h = N<float>(N_GET_ENTITY_HEADING, g_vip.obj);
    }
    if (!NB(N<int>(N_IS_NAMED_RENDERTARGET_REGISTERED, "arena_roulette"))) N(N_REGISTER_NAMED_RENDERTARGET, "arena_roulette", 0);
    // (the link needs the screen's model in memory: from the arena, 130 m away, it is not streamed in and the link failed)
    LoadModel(m);
    for (int k = 0; k < 40 && !NB(N<int>(N_IS_NAMED_RENDERTARGET_LINKED, m)); ++k) { N(N_LINK_NAMED_RENDERTARGET, m); if (!NB(N<int>(N_IS_NAMED_RENDERTARGET_LINKED, m))) Wait(50); }
    if (!NB(N<int>(N_IS_NAMED_RENDERTARGET_LINKED, m))) { Log("arena vip: the podium's screen is not linked"); return false; }
    g_vip.rt = N<int>(N_GET_NAMED_RENDERTARGET_RENDER_ID, "arena_roulette"); g_vip.rtOn = true;   // (any int, negative ones too)
    return true;
}
static void AwVipDraw() {   // the movie on the podium's screen: g_everyFrame, so once at the start of every frame (until
    // 2026-11-15 drawn in the wheel's tick: one frame in about twenty was black, those where the loop had waited inside)
    if (!g_vip.active || !g_vip.rtOn || !g_aw.wheelMovie || !g_aw.wheelUntil) return;
    N(N_SET_TEXT_RENDER_ID, g_vip.rt); N(N_SET_SCRIPT_GFX_DRAW_ORDER, 4); N(N_SET_SCRIPT_GFX_DRAW_BEHIND_PAUSEMENU, 1);
    if (g_vip.full) N(N_DRAW_SCALEFORM_MOVIE_FULLSCREEN, g_aw.wheelMovie, 255, 255, 255, 255, 0);
    else N(N_DRAW_SCALEFORM_MOVIE, g_aw.wheelMovie, 0.5f, 0.5f, 1.f, 1.f, 255, 255, 255, 255, 0);
    N(N_SET_TEXT_RENDER_ID, N<int>(N_GET_DEFAULT_SCRIPT_RENDERTARGET_RENDER_ID));
}
static void AwVipEnd() {   // off the podium, back to the box's view (AwBoxHold hides you again)
    if (g_everyFrame == AwVipDraw) g_everyFrame = nullptr;
    if (!g_vip.active) return;
    g_vip.active = false;
    int me = Me();
    N(N_CLEAR_PED_TASKS_IMMEDIATELY, me);
    N(N_SET_ENTITY_COORDS, me, AW_CENTRE.x, AW_CENTRE.y - 55.f, g_aw.floorZ + 44.f, 0, 0, 0, 0);
    if (g_aw.boxCam) { N(N_SET_CAM_FOV, g_aw.boxCam, 55.f); AwTrapCamSet(-1); }
}
static void AwVipRelease() {   // the event is over
    AwVipEnd();
    if (g_vip.rtOn && NB(N<int>(N_IS_NAMED_RENDERTARGET_REGISTERED, "arena_roulette"))) N(N_RELEASE_NAMED_RENDERTARGET, "arena_roulette");
    if (g_vip.interior) N(N_UNPIN_INTERIOR, g_vip.interior);
    if (g_vip.iplMine && NB(N<int>(N_IS_IPL_ACTIVE, "xs_arena_interior_vip"))) N(N_REMOVE_IPL, "xs_arena_interior_vip");
    int fit = g_vip.fit, full = g_vip.full;
    g_vip = AwVip(); g_vip.fit = fit; g_vip.full = full;
}
static void AwVipClip(const char *clip, int flags) {
    N(N_TASK_PLAY_ANIM_ADVANCED, Me(), g_vip.dict, clip, g_vip.at.x, g_vip.at.y, g_vip.at.z, 0.f, 0.f, g_vip.h, 4.f, -4.f, -1, flags, 0.f, 2, 0);
}
static int AwVipMs(const char *clip, int fallback) {
    float d = N<float>(N_GET_ANIM_DURATION, g_vip.dict, clip);
    return d > 0.1f && d < 20.f ? (int)(d * 1000.f) : fallback;
}
static bool AwVipStart() {   // up to the podium; the times of the clips and of the spin
    int me = Me();
    g_vip.dict = NB(N<int>(N_IS_PED_MALE, me)) ? "anim@arena@prize_wheel@male" : "anim@arena@prize_wheel@female";
    if (!LoadAnimDict(g_vip.dict)) { Log("arena vip: no %s", g_vip.dict); return false; }
    N(N_FREEZE_ENTITY_POSITION, me, 0); N(N_SET_ENTITY_COLLISION, me, 1, 1); N(N_SET_ENTITY_VISIBLE, me, 1, 0); N(N_SET_ENTITY_INVINCIBLE, me, 1);
    N(N_SET_ENTITY_COORDS, me, g_vip.at.x, g_vip.at.y - 2.f, g_vip.at.z + 0.1f, 0, 0, 0, 0);
    g_vip.active = true; g_vip.camSet = false; g_vip.stage = 0;
    g_everyFrame = AwVipDraw;
    N(N_FORCE_ROOM_FOR_ENTITY, me, g_vip.interior, AW_VIP_ROOM);
    AwVipClip("enter", 2);
    int t = Now();
    g_vip.t0 = t;
    g_vip.enterEnd = t + AwVipMs("enter", 1500);
    int spin = AwVipMs("spin", 1500);
    g_vip.spinAt = g_vip.enterEnd + spin * 2 / 5;   // the wheel goes as the arm comes down
    g_vip.spinEnd = g_vip.enterEnd + spin;
    g_vip.stopAt = g_vip.spinAt + 5000;            // SPIN_WHEEL's 5 s
    g_vip.winEnd = std::max(g_vip.stopAt, g_vip.spinEnd) + AwVipMs(g_vip.win, 2500);
    g_vip.exitEnd = g_vip.winEnd + std::min(AwVipMs("exit_win", 1500), 3000);
    Log("arena vip: at the podium (%s), spin at +%d, stop +%d, back +%d", g_vip.dict, g_vip.spinAt - t, g_vip.stopAt - t, g_vip.exitEnd - t);
    return true;
}
static void AwWheelRelease() {
    AwVipEnd();
    if (g_aw.wheelMovie) N(N_SET_SCALEFORM_MOVIE_AS_NO_LONGER_NEEDED, &g_aw.wheelMovie);
    g_aw.wheelMovie = 0; g_aw.wheelUntil = 0;
}
static int AwApGet();
static void AwMineDrop(const Vec3 &p) {   // a mine left by an RC Bandito: armed in 1.5 s, goes off once
    AwTrap t; t.kind = AWT_MINE; t.p = p; t.once = true;
    g_aw.trapList.push_back(t);
    AwTrapMake(g_aw.trapList.back());
    g_aw.trapList.back().nextAt = Now() + 1500;
}
static void AwEmpAt(const Vec3 &p, const std::string &by) {   // a drone's pulse: the cars within 10 m stall for 3 s (not its own side's)
    g_aw.empFxAt = Now(); g_aw.empFxPt = p;
    Sound("Bomb_Passed", "DLC_AW_Hot_Bomb_Sounds");
    int w = AwWho(by);
    bool friendly = w >= 0 && g_aw.botList[(size_t)w].team == 1;
    if (!friendly && Exists(g_aw.myVeh) && Dist(Pos(g_aw.myVeh), p) < 10.f) { g_aw.empUntil = Now() + 3000; Notify("~r~EMP!~s~ Your engine is out for a moment."); }
    for (auto &b : g_aw.botList) if (!AwRemote(b) && b.team != 1 && Exists(b.veh) && Dist(Pos(b.veh), p) < 10.f) b.empUntil = Now() + 3000;
}
static void AwEmpTick() {
    if (g_aw.empUntil) {
        if (Now() < g_aw.empUntil) { if (Exists(g_aw.myVeh)) N(N_SET_VEHICLE_ENGINE_ON, g_aw.myVeh, 0, 1, 1); }
        else { g_aw.empUntil = 0; if (Exists(g_aw.myVeh)) N(N_SET_VEHICLE_ENGINE_ON, g_aw.myVeh, 1, 1, 0); }
    }
    for (auto &b : g_aw.botList) {
        if (b.empUntil) {
            if (Now() < b.empUntil) { if (Exists(b.veh)) N(N_SET_VEHICLE_ENGINE_ON, b.veh, 0, 1, 1); }
            else { b.empUntil = 0; if (Exists(b.veh)) N(N_SET_VEHICLE_ENGINE_ON, b.veh, 1, 1, 0); b.retaskAt = 0; }
        }
        if (b.gadAt && Now() - b.gadAt < 700)   // another player's drone
            N(N_DRAW_MARKER, 28, b.gadPt.x, b.gadPt.y, b.gadPt.z, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.45f, 0.45f, 0.45f, 255, 140, 0, 200, 0, 0, 2, 0, 0, 0, 0);
    }
    int fx = Now() - g_aw.empFxAt;
    if (g_aw.empFxAt && fx < 500) { float r = 10.f * fx / 500.f; N(N_DRAW_MARKER, 28, g_aw.empFxPt.x, g_aw.empFxPt.y, g_aw.empFxPt.z, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, r, r, r, 80, 160, 255, 90, 0, 0, 2, 0, 0, 0, 0); }
}
static void AwHitCar(int veh) {   // a turret's hit on a car: 35 off its body, 30 off its engine (below zero it burns)
    if (!Exists(veh)) return;
    N(N_SET_VEHICLE_BODY_HEALTH, veh, std::max(0.f, N<float>(N_GET_VEHICLE_BODY_HEALTH, veh) - 35.f));
    N(N_SET_VEHICLE_ENGINE_HEALTH, veh, N<float>(N_GET_VEHICLE_ENGINE_HEALTH, veh) - 30.f);
}
// The arena's own turret posts (2026-11-13): the interior has them as entity sets, one per theme, six posts on top of the
// stands (xs_prop_arena_turret_post_01a and its _sf / _wl versions; places from xs_x18dlc_int_01.ytyp, in the interior's
// own coordinates). The box's turret sits on the four along the long sides; the two at the far ends are too far from
// where the events are played.
static const float AW_TURRET_LOCAL[4][2] = {{-83.38f, 93.98f}, {83.48f, 93.98f}, {83.43f, -93.93f}, {-83.53f, -93.93f}};
static const float AW_TURRET_BASE = 39.f, AW_TURRET_TOP = 16.28f;   // the posts' foot in the interior, their height
static void AwTurretPost(int k) {   // one of the four turret posts along the arena's long sides, looking in
    g_aw.turretAt = ((k % 4) + 4) % 4;
    Vec3 w{};
    if (g_aw.interior) w = N<Vec3>(N_GET_OFFSET_FROM_INTERIOR_IN_WORLD_COORDS, g_aw.interior, AW_TURRET_LOCAL[g_aw.turretAt][0], AW_TURRET_LOCAL[g_aw.turretAt][1], AW_TURRET_BASE + AW_TURRET_TOP + 2.2f);
    float away = std::hypot(w.x - AW_CENTRE.x, w.y - AW_CENTRE.y);
    if (!g_aw.interior || away < 60.f || away > 250.f) {   // no such place in this interior: over the arena's edge, as before
        float a = 0.7854f + 1.5708f * (float)g_aw.turretAt;
        w = V3(AW_CENTRE.x + std::cos(a) * 46.f, AW_CENTRE.y + std::sin(a) * 46.f, g_aw.floorZ + 16.f);
        away = 46.f;
    }
    g_aw.gadPos = w;
    g_aw.gadYaw = std::atan2(-(AW_CENTRE.x - w.x), AW_CENTRE.y - w.y) * 57.2958f;
    g_aw.gadPitch = -std::atan2(w.z - (g_aw.floorZ + 1.f), away) * 57.2958f;   // at the middle of the floor
    Log("arena gadget: turret post %d at %.1f %.1f %.1f (%.0f m from the middle), yaw %.0f pitch %.0f", g_aw.turretAt, w.x, w.y, w.z, away, g_aw.gadYaw, g_aw.gadPitch);
}
static void AwGadgetEnd() {
    if (g_aw.gadget == AWG_NONE) return;
    Log("arena gadget: %s over", AW_GADGET_NAMES[g_aw.gadget]);
    int me = Me();
    if (g_aw.gadget == AWG_RC && Exists(g_aw.gadgetVeh) && !Dead(me)) { Vec3 p = Pos(g_aw.gadgetVeh); N(N_SET_ENTITY_COORDS, me, p.x, p.y, p.z + 1.f, 0, 0, 0, 0); }
    if (Exists(g_aw.gadgetVeh)) DeleteEntity(g_aw.gadgetVeh);
    if (Exists(g_aw.gadgetObj)) DeleteEntity(g_aw.gadgetObj);
    g_aw.gadgetVeh = g_aw.gadgetObj = 0;
    if (g_aw.gadgetCam) {
        if (g_aw.boxCam) N(N_SET_CAM_ACTIVE, g_aw.boxCam, 1);
        N(N_SET_CAM_ACTIVE, g_aw.gadgetCam, 0); N(N_DESTROY_CAM, g_aw.gadgetCam, 0); g_aw.gadgetCam = 0;
    }
    g_aw.gadget = AWG_NONE;
    if (g_aw.inBox) { AwBoxCam(true); AwTrapCamSet(-1); }   // back to the box's view
}
static bool AwGadgetStart(int k) {
    if (!g_aw.inBox || g_aw.gadget != AWG_NONE || g_aw.phase != AWP_PLAYING) return false;
    int me = Me(); float h = 0.f;
    if (k == AWG_RC) {
        uint32_t m = Joaat("rcbandito");
        if (!NB(N<int>(N_IS_MODEL_VALID, m))) return false;
        Vec3 p = AwSpawnPoint(h);
        int v = AwCar("rcbandito", p, h);
        if (!Exists(v) || (uint32_t)N<int>(N_GET_ENTITY_MODEL, v) != m) { if (Exists(v)) DeleteEntity(v); return false; }
        AwBoxCam(false);
        N(N_FREEZE_ENTITY_POSITION, me, 0); N(N_SET_ENTITY_COLLISION, me, 1, 1);
        N(N_SET_ENTITY_COORDS, me, p.x, p.y, p.z + 1.f, 0, 0, 0, 0);
        N(N_SET_PED_INTO_VEHICLE, me, v, -1);
        N(N_SET_ENTITY_VISIBLE, me, 0, 0); N(N_SET_ENTITY_INVINCIBLE, me, 1);
        g_aw.gadgetVeh = v; g_aw.gadgetMines = 3; g_aw.gadgetUntil = Now() + 60000;
    } else if (k == AWG_DRONE || k == AWG_TURRET) {
        if (k == AWG_DRONE) {
            uint32_t m = 0;
            for (const char *n : {"xs_prop_arena_drone_01", "xs_prop_arena_drone_02", "ba_prop_battle_drone_quad"}) if (NB(N<int>(N_IS_MODEL_VALID, Joaat(n)))) { m = Joaat(n); break; }
            g_aw.gadPos = V3(AW_CENTRE.x, AW_CENTRE.y - 20.f, g_aw.floorZ + 10.f);
            if (m && LoadModel(m)) {
                g_aw.gadgetObj = N<int>(N_CREATE_OBJECT_NO_OFFSET, m, g_aw.gadPos.x, g_aw.gadPos.y, g_aw.gadPos.z, 0, 0, 0, 0);
                N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m);
                if (Exists(g_aw.gadgetObj)) { N(N_SET_ENTITY_COLLISION, g_aw.gadgetObj, 0, 0); N(N_FREEZE_ENTITY_POSITION, g_aw.gadgetObj, 1); }
            }
            g_aw.gadYaw = 0.f; g_aw.gadPitch = -20.f; g_aw.gadgetUntil = Now() + 45000;
        } else { AwTurretPost(Rand(4)); g_aw.gadgetUntil = Now() + 30000; }
        if (g_aw.trapCam >= 0) AwTrapCamSet(-1);
        g_aw.gadgetCam = N<int>(N_CREATE_CAM, "DEFAULT_SCRIPTED_CAMERA", 1);
        N(N_SET_CAM_FOV, g_aw.gadgetCam, k == AWG_TURRET ? 30.f : 60.f);   // the turret's posts are over 100 m from the floor's middle: a gun sight's view
        if (g_aw.boxCam) N(N_SET_CAM_ACTIVE, g_aw.boxCam, 0);
        N(N_SET_CAM_ACTIVE, g_aw.gadgetCam, 1);
    } else return false;
    g_aw.gadget = k; g_aw.gadgetNext = 0; g_aw.gadgetSendAt = 0;
    Log("arena gadget: %s (%d s)", AW_GADGET_NAMES[k], (g_aw.gadgetUntil - Now()) / 1000);
    return true;
}
static void AwRcMine() {   // the RC Bandito leaves a mine behind it
    int v = g_aw.gadgetVeh;
    if (g_aw.gadget != AWG_RC || !Exists(v) || g_aw.gadgetMines <= 0 || Now() < g_aw.gadgetNext) return;
    Vec3 p = N<Vec3>(N_GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS, v, 0.f, -1.6f, -0.15f);
    AwMineDrop(p);
    AwSend("awe", "M|" + AwPt(p) + "|" + AwMyName());
    --g_aw.gadgetMines; g_aw.gadgetNext = Now() + 1500;
    Sound("Bomb_Passed", "DLC_AW_Hot_Bomb_Sounds");
    Log("arena gadget: a mine dropped at %.1f %.1f %.1f (%d left)", p.x, p.y, p.z, g_aw.gadgetMines);
}
static void AwDronePulse() {
    if (g_aw.gadget != AWG_DRONE || Now() < g_aw.gadgetNext) return;
    g_aw.gadgetNext = Now() + 8000;
    AwEmpAt(g_aw.gadPos, "");
    AwSend("awe", "E|" + AwPt(g_aw.gadPos) + "|" + AwMyName());
    int n = 0; for (auto &b : g_aw.botList) if (b.empUntil > Now()) ++n;
    Log("arena gadget: EMP pulse at %.1f %.1f %.1f (%d bots stalled)", g_aw.gadPos.x, g_aw.gadPos.y, g_aw.gadPos.z, n);
}
static void AwTurretShot() {   // from the post along the aim; whose car it hits takes the damage on its own game
    int me = Me(), now = Now();
    if (g_aw.gadget != AWG_TURRET || now < g_aw.gadgetNext) return;
    g_aw.gadgetNext = now + 140;
    Vec3 d = CamDir(g_aw.gadPitch, g_aw.gadYaw), p = g_aw.gadPos;
    Vec3 from = V3(p.x + d.x * 2.f, p.y + d.y * 2.f, p.z + d.z * 2.f), to = V3(p.x + d.x * 300.f, p.y + d.y * 300.f, p.z + d.z * 300.f);
    N(N_SHOOT_SINGLE_BULLET_BETWEEN_COORDS_IGNORE_ENTITY, from.x, from.y, from.z, to.x, to.y, to.z, 5, 1, Joaat("VEHICLE_WEAPON_TURRET_INSURGENT"), me, 1, 0, -1.f, me, 0);
    int hit = 0, ent = 0; Vec3 end{}, nrm{};
    int st = N<int>(N_START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE, from.x, from.y, from.z, to.x, to.y, to.z, 3, me, 7);
    if (st) N<int>(N_GET_SHAPE_TEST_RESULT, st, &hit, &end, &nrm, &ent);
    if (!hit || !ent) return;
    for (auto &b : g_aw.botList) {
        if (b.veh != ent || b.team == 1) continue;
        if (!AwRemote(b)) { AwHitCar(b.veh); Log("arena gadget: turret hit a bot (engine %.0f)", N<float>(N_GET_VEHICLE_ENGINE_HEALTH, b.veh)); }
        else if (now >= g_aw.gadgetSendAt) { g_aw.gadgetSendAt = now + 200; AwSend("awe", "S|" + b.name + "|" + AwMyName()); }
        break;
    }
}
static void AwGadgetTick() {
    if (g_aw.gadget == AWG_NONE) return;
    int me = Me(), now = Now(), left = std::max(0, (g_aw.gadgetUntil - now + 999) / 1000);
    if (g_aw.gadget == AWG_RC) {
        int v = g_aw.gadgetVeh;
        N(N_SET_ENTITY_VISIBLE, me, 0, 0); N(N_SET_ENTITY_INVINCIBLE, me, 1);
        bool gone = !Exists(v) || Dead(v) || !NB(N<int>(N_IS_VEHICLE_DRIVEABLE, v, 0)) || Dead(me) || !NB(N<int>(N_IS_PED_IN_ANY_VEHICLE, me, 0));
        if (gone || now >= g_aw.gadgetUntil) { if (gone) Notify("Your ~b~RC Bandito~s~ is gone."); AwGadgetEnd(); return; }
        if (JustPressed(86)) AwRcMine();
        Help("RC Bandito: " + std::to_string(left) + " s~n~~INPUT_VEH_HORN~ Drop a mine (" + std::to_string(g_aw.gadgetMines) + " left)");
        return;
    }
    // the drone and the turret: a camera of their own, flown / aimed with everything else off
    N(N_DISABLE_ALL_CONTROL_ACTIONS, 0);
    if (now >= g_aw.gadgetUntil || NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 2, 202))) { AwGadgetEnd(); return; }
    float aim = g_aw.gadget == AWG_TURRET ? 0.5f : 1.f;   // (slower through the turret's narrow view)
    g_aw.gadYaw -= N<float>(N_GET_DISABLED_CONTROL_NORMAL, 0, 1) * 5.f * aim;
    g_aw.gadPitch = std::max(-85.f, std::min(40.f, g_aw.gadPitch - N<float>(N_GET_DISABLED_CONTROL_NORMAL, 0, 2) * 4.f * aim));
    if (g_aw.gadget == AWG_DRONE) {
        float dt = std::min(0.1f, N<float>(N_GET_FRAME_TIME));
        float speed = NB(N<int>(N_IS_DISABLED_CONTROL_PRESSED, 0, 21)) ? 22.f : 11.f;
        float fw = -N<float>(N_GET_DISABLED_CONTROL_NORMAL, 0, 31), side = N<float>(N_GET_DISABLED_CONTROL_NORMAL, 0, 30);
        float up = (NB(N<int>(N_IS_DISABLED_CONTROL_PRESSED, 0, 22)) ? 1.f : 0.f) - (NB(N<int>(N_IS_DISABLED_CONTROL_PRESSED, 0, 36)) ? 1.f : 0.f);
        float y = g_aw.gadYaw * 0.0174533f;
        Vec3 &p = g_aw.gadPos;
        p.x += (-std::sin(y) * fw + std::cos(y) * side) * speed * dt;
        p.y += (std::cos(y) * fw + std::sin(y) * side) * speed * dt;
        p.z += up * speed * dt;
        float r = std::hypot(p.x - AW_CENTRE.x, p.y - AW_CENTRE.y);   // inside the arena: 70 m from its middle, just over the floor to 30 m up
        if (r > 70.f) { p.x = AW_CENTRE.x + (p.x - AW_CENTRE.x) * 70.f / r; p.y = AW_CENTRE.y + (p.y - AW_CENTRE.y) * 70.f / r; }
        p.z = std::max(g_aw.floorZ + 1.2f, std::min(g_aw.floorZ + 30.f, p.z));
        if (Exists(g_aw.gadgetObj)) { N(N_SET_ENTITY_COORDS_NO_OFFSET, g_aw.gadgetObj, p.x, p.y, p.z, 0, 0, 0); N(N_SET_ENTITY_HEADING, g_aw.gadgetObj, g_aw.gadYaw); }
        N(N_SET_CAM_COORD, g_aw.gadgetCam, p.x, p.y, p.z - 0.15f);
        if (now >= g_aw.gadgetSendAt) { g_aw.gadgetSendAt = now + 250; AwSend("awe", "D|" + AwPt(p) + "|" + AwMyName()); }
        if (NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 0, 24))) AwDronePulse();
        int cd = std::max(0, (g_aw.gadgetNext - now + 999) / 1000);
        Help("Battle Drone: " + std::to_string(left) + " s~n~~INPUT_ATTACK~ EMP pulse" + (cd ? " (" + std::to_string(cd) + " s)" : std::string()) + "~n~~INPUT_JUMP~ / ~INPUT_DUCK~ Up / Down~n~~INPUT_SPRINT~ Boost~n~~INPUT_FRONTEND_CANCEL~ Back to the box");
    } else {
        bool next = NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 0, 175)), prev = NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 0, 174));
        if (next || prev) AwTurretPost(g_aw.turretAt + (next ? 1 : -1));
        N(N_SET_CAM_COORD, g_aw.gadgetCam, g_aw.gadPos.x, g_aw.gadPos.y, g_aw.gadPos.z);
        if (NB(N<int>(N_IS_DISABLED_CONTROL_PRESSED, 0, 24))) AwTurretShot();
        Help("Turret: " + std::to_string(left) + " s~n~~INPUT_ATTACK~ Fire~n~~INPUT_CELLPHONE_LEFT~ ~INPUT_CELLPHONE_RIGHT~ Next turret~n~~INPUT_FRONTEND_CANCEL~ Back to the box");
    }
    N(N_SET_CAM_ROT, g_aw.gadgetCam, g_aw.gadPitch, 0.f, g_aw.gadYaw, 2);
    Crosshair();
}
// the wheel: forced >= 0 is a test's prize, free
static std::string AwWheelLabel() {   // the prize's name under the wheel
    int p = g_aw.wheelPrize;
    return p == 0 ? Money(g_aw.wheelValue) : p == 1 ? std::to_string(g_aw.wheelValue) + " RP" : p == 2 ? std::to_string(g_aw.wheelValue) + " Arena Points" : p == 6 ? AwTeeName(g_aw.wheelTee) : AW_WHEEL_NAMES[p];
}
// ---- another player's spin on the podium's screen (2026-11-15): the spinner's game tells the others the segment and the
// prize as the wheel starts turning ("awe V|segment|prize|name"); a game in the box plays the same spin on its own copy of
// the movie, drawn on its podium's screen (the VIP box, AwVipLoad), and names the prize under it. One spin at a time: yours
// waits while another's is on. What they see of the spinner up there (the clips) is LocalOnline's puppet, not this.
struct AwRemoteWheel { int movie = 0, labelAt = 0, until = 0, nextLabel = 0; std::string label, who; };
static AwRemoteWheel g_awRw;
static void AwRemoteDraw() {   // g_everyFrame while another's spin is on (as AwVipDraw for yours)
    if (!g_awRw.until || !g_awRw.movie || !g_vip.rtOn) return;
    N(N_SET_TEXT_RENDER_ID, g_vip.rt); N(N_SET_SCRIPT_GFX_DRAW_ORDER, 4); N(N_SET_SCRIPT_GFX_DRAW_BEHIND_PAUSEMENU, 1);
    N(N_DRAW_SCALEFORM_MOVIE, g_awRw.movie, 0.5f, 0.5f, 1.f, 1.f, 255, 255, 255, 255, 0);
    N(N_SET_TEXT_RENDER_ID, N<int>(N_GET_DEFAULT_SCRIPT_RENDERTARGET_RENDER_ID));
}
static void AwRemoteWheelEnd() {
    if (g_everyFrame == AwRemoteDraw) g_everyFrame = nullptr;
    if (g_awRwCam && g_aw.boxCam) { N(N_SET_CAM_FOV, g_aw.boxCam, 55.f); AwTrapCamSet(-1); }   // back to the box's view
    if (g_awRwRender) N(N_RENDER_SCRIPT_CAMS, 0, 1, 500, 1, 0, 0);
    g_awRwCam = g_awRwRender = false;
    if (g_awRw.movie) N(N_SET_SCALEFORM_MOVIE_AS_NO_LONGER_NEEDED, &g_awRw.movie);
    g_awRw = AwRemoteWheel();
}
static void AwRemoteWheelStart(int seg, const std::string &label, const std::string &who) {
    if (!g_aw.inBox || g_aw.wheelUntil || g_awRw.until || seg < 0 || seg > 7) { Log("arena wheel: %s's spin not shown (in the box %d, wheel %d)", who.c_str(), (int)g_aw.inBox, (int)(g_aw.wheelUntil || g_awRw.until)); return; }
    if (!AwVipLoad()) { Log("arena wheel: %s's spin: no podium screen", who.c_str()); return; }
    int mv = N<int>(N_REQUEST_SCALEFORM_MOVIE, "SPIN_THE_WHEEL");
    for (int k = 0; k < 100 && !NB(N<int>(N_HAS_SCALEFORM_MOVIE_LOADED, mv)); ++k) Wait(20);
    if (!NB(N<int>(N_HAS_SCALEFORM_MOVIE_LOADED, mv))) { N(N_SET_SCALEFORM_MOVIE_AS_NO_LONGER_NEEDED, &mv); return; }
    if (g_vip.fit == 2) N(N_SET_SCALEFORM_MOVIE_TO_USE_SUPER_LARGE_RT, mv, 1);
    auto call = [mv](const char *m) { N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, mv, m); };
    call("SET_WHEEL_STYLE"); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, 1); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, 8); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_BOOL, 0); N(N_END_SCALEFORM_MOVIE_METHOD);
    for (int k = 0; k < 8; ++k) {
        call("SET_SEGMENT"); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, k); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, AW_SEGS[k].type);
        N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, AW_SEGS[k].value); N(N_END_SCALEFORM_MOVIE_METHOD);
    }
    call("SPIN_WHEEL"); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, seg); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, 3);
    N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_FLOAT, 5.f); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_FLOAT, 2.f); N(N_END_SCALEFORM_MOVIE_METHOD);
    g_awRw.movie = mv; g_awRw.label = label; g_awRw.who = who;
    g_awRw.labelAt = Now() + 4700; g_awRw.until = Now() + 11000;
    g_everyFrame = AwRemoteDraw;
    if (g_aw.boxCam && g_aw.gadget == AWG_NONE) {   // the box's camera turns to the podium, as for your own spin (off the Trap
        if (g_aw.trapCam >= 0) AwTrapCamSet(-1);    // Cam); held there every frame by AwRemoteWheelTick
        g_awRwCam = true;
        // (a spectator's box view can be the game's own camera, the box's scripted one not rendering: on for the spin)
        if (N<int>(N_GET_RENDERING_CAM) != g_aw.boxCam) { N(N_SET_CAM_ACTIVE, g_aw.boxCam, 1); N(N_RENDER_SCRIPT_CAMS, 1, 1, 500, 1, 0, 0); g_awRwRender = true; }
    }
    Notify("~o~" + who + "~s~ spins the Arena War Wheel.");
    Log("arena wheel: %s's spin on the podium: segment %d, %s", who.c_str(), seg, label.c_str());
}
static void AwRemoteWheelTick() {
    if (!g_awRw.until) return;
    int t = Now();
    if (t >= g_awRw.until || !g_aw.inBox) { AwRemoteWheelEnd(); return; }
    if (g_awRwCam && g_aw.boxCam) {   // high behind the podium, as the spinner's own view (the box's view pointed at the arena
        Vec3 c = g_vip.at;            // until the next frame when set only once)
        float r = g_vip.h * 3.14159265f / 180.f, fx = -std::sin(r), fy = std::cos(r);
        N(N_STOP_CAM_POINTING, g_aw.boxCam);
        N(N_SET_CAM_COORD, g_aw.boxCam, c.x - fx * 4.0f, c.y - fy * 4.0f, c.z + 6.3f);
        N(N_SET_CAM_ROT, g_aw.boxCam, -54.f, 0.f, g_vip.h, 2);
        N(N_SET_CAM_FOV, g_aw.boxCam, 58.f);
    }
    if (t >= g_awRw.labelAt && t >= g_awRw.nextLabel) {   // the prize under the wheel once its win flash ends, as on the spinner's game
        N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, g_awRw.movie, "SET_LABEL_TEXT"); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_TEXTURE_NAME_STRING, g_awRw.label.c_str()); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_BOOL, 0); N(N_END_SCALEFORM_MOVIE_METHOD);
        if (!g_awRw.nextLabel) Notify("~o~" + g_awRw.who + "~s~ won " + g_awRw.label + " on the Arena War Wheel.");
        g_awRw.nextLabel = t + 500;
    }
}
static void AwWheelSpin(int forced) {
    if (!g_aw.inBox || g_aw.gadget != AWG_NONE || g_aw.wheelUntil || g_aw.phase != AWP_PLAYING) return;
    if (g_awRw.until) { Notify("~o~" + g_awRw.who + "~s~ is spinning the wheel."); return; }   // one spin at a time, as at the podium
    if (forced < 0) {
        if (g_aw.wheelSpins > 0) { PayWhat why("Arena War Wheel"); if (!Pay(5000)) return; }
        ++g_aw.wheelSpins;
    }
    int r = Rand(100), p = forced >= 0 ? forced % 7 : r < 20 ? 3 : r < 40 ? 4 : r < 60 ? 5 : r < 74 ? 0 : r < 82 ? 1 : r < 90 ? 2 : 6;
    int tee = p == 6 ? AwTeeDraw() : -1;
    if (p == 6 && tee < 0) p = 2;   // every tee won already (or none in this game): Arena Points
    // the segment: cash $2,500 (60 %) or $10,000; a gadget on its own star or on the spare one (one time in four)
    int seg = p == 0 ? (Rand(100) < 60 ? 1 : 7) : p == 1 ? 3 : p == 2 ? 5 : p == 6 ? 6 : p == 3 ? 0 : p == 4 ? 2 : 4;
    g_aw.wheelTee = tee;
    g_aw.wheelPrize = p; g_aw.wheelSeg = seg; g_aw.wheelValue = AW_SEGS[seg].value;
    g_vip.win = (p == 0 && g_aw.wheelValue >= 10000) || p == 6 ? "win_big_a" : p >= 3 ? "win_med_a" : "win_small_a";
    bool vip = AwVipLoad() && AwVipStart();   // up at the VIP box's podium, or the HUD wheel
    if (!g_aw.wheelMovie) {
        g_aw.wheelMovie = N<int>(N_REQUEST_SCALEFORM_MOVIE, "SPIN_THE_WHEEL");
        for (int k = 0; k < 100 && !NB(N<int>(N_HAS_SCALEFORM_MOVIE_LOADED, g_aw.wheelMovie)); ++k) Wait(20);
    }
    if (vip && g_vip.fit == 1) N(N_SET_SCALEFORM_MOVIE_TO_USE_LARGE_RT, g_aw.wheelMovie, 1);
    if (vip && g_vip.fit == 2) N(N_SET_SCALEFORM_MOVIE_TO_USE_SUPER_LARGE_RT, g_aw.wheelMovie, 1);
    AwWheelCall("SET_WHEEL_STYLE"); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, vip ? 1 : 0); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, 8); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_BOOL, vip ? 0 : 1); N(N_END_SCALEFORM_MOVIE_METHOD);
    for (int k = 0; k < 8; ++k) {
        AwWheelCall("SET_SEGMENT"); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, k); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, AW_SEGS[k].type);
        N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, AW_SEGS[k].value); N(N_END_SCALEFORM_MOVIE_METHOD);
    }
    if (vip) {   // the spin itself when the arm comes down (AwVipTick)
        g_aw.wheelLabelAt = g_vip.spinAt + 4700;
        g_aw.wheelUntil = g_vip.exitEnd;
        return;
    }
    AwWheelCall("SPIN_WHEEL"); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, seg); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, 3);
    N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_FLOAT, 5.f); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_FLOAT, 2.f); N(N_END_SCALEFORM_MOVIE_METHOD);
    if (!g_aw.solo) AwSend("awe", "V|" + std::to_string(seg) + "|" + AwWheelLabel() + "|" + AwMyName());   // the others see it on their podium
    g_aw.wheelLabelAt = Now() + 4700;   // the spin and its win flash (the movie plays its own sounds and names the segment)
    g_aw.wheelUntil = Now() + 6500;     // then our name of the prize under the wheel (a gadget's star says only "Power Up"), then paid
}
static void AwVipTick() {   // the clips one after another, the camera, the spin, the movie on the podium's screen
    int t = Now(), me = Me();
    if (!g_vip.camSet && g_aw.boxCam) {   // high behind you: the clips stand you in the middle of the podium, facing the
        // wheel's top (the podium's heading), so from there the whole wheel reads the right way up around you
        Vec3 c = g_vip.at;
        float r = g_vip.h * 3.14159265f / 180.f, fx = -std::sin(r), fy = std::cos(r);   // the podium's forward
        // (aimed by its angles: pointed at the podium the box's camera still looked over it, the podium low in the picture)
        N(N_STOP_CAM_POINTING, g_aw.boxCam);
        N(N_SET_CAM_COORD, g_aw.boxCam, c.x - fx * 4.0f, c.y - fy * 4.0f, c.z + 6.3f);
        N(N_SET_CAM_ROT, g_aw.boxCam, -54.f, 0.f, g_vip.h, 2);
        N(N_SET_CAM_FOV, g_aw.boxCam, 58.f);
        g_vip.camSet = true;
    }
    if (g_vip.stage == 0 && t >= g_vip.enterEnd) { AwVipClip("spin", 2); g_vip.stage = 1; }
    if (g_vip.stage == 1 && t >= g_vip.spinAt) {
        AwWheelCall("SPIN_WHEEL"); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, g_aw.wheelSeg); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, 3);
        N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_FLOAT, 5.f); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_FLOAT, 2.f); N(N_END_SCALEFORM_MOVIE_METHOD);
        if (!g_aw.solo) AwSend("awe", "V|" + std::to_string(g_aw.wheelSeg) + "|" + AwWheelLabel() + "|" + AwMyName());   // the others see it on their podium
        g_vip.stage = 2;
    }
    if (g_vip.stage == 2 && t >= g_vip.spinEnd) { AwVipClip("spinning_idle", 1); g_vip.stage = 3; }
    if (g_vip.stage == 3 && t >= g_vip.stopAt) { AwVipClip(g_vip.win, 2); g_vip.stage = 4; }
    if (g_vip.stage == 4 && t >= g_vip.winEnd) { AwVipClip("exit_win", 2); g_vip.stage = 5; }
    N(N_SET_ENTITY_INVINCIBLE, me, 1);
    // (the movie on the podium's screen: AwVipDraw, every frame)
}
static void AwWheelTick() {
    if (!g_aw.wheelUntil) return;
    int left = g_aw.wheelUntil - Now();
    if (left > 0) {   // the wheel spins, flashes its prize, names it
        if (g_aw.wheelLabelAt && Now() >= g_aw.wheelLabelAt) {   // every half second until paid: the movie writes its own label as its win flash ends
            std::string t = AwWheelLabel();
            AwWheelCall("SET_LABEL_TEXT"); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_TEXTURE_NAME_STRING, t.c_str()); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_BOOL, 0); N(N_END_SCALEFORM_MOVIE_METHOD);
            g_aw.wheelLabelAt = Now() + 500;
        }
        if (g_vip.active) AwVipTick();
        else if (g_aw.wheelMovie) N(N_DRAW_SCALEFORM_MOVIE_FULLSCREEN, g_aw.wheelMovie, 255, 255, 255, 255, 0);
        return;
    }
    g_aw.wheelUntil = 0; g_aw.wheelLabelAt = 0;
    AwVipEnd();
    int p = g_aw.wheelPrize, v = g_aw.wheelValue;
    if (p >= 3 && p <= 5 && !AwGadgetStart(p - 2)) { p = 2; v = 25; }   // no such gadget in this game: Arena Points
    if (p == 0) { AddCash(v); Notify("~o~Arena War Wheel:~s~ " + Money(v)); }
    else if (p == 1) { GiveRP(v, nullptr); Notify("~o~Arena War Wheel:~s~ " + std::to_string(v) + " RP"); }
    else if (p == 2) { AcidSet("arena_ap", AwApGet() + v); Notify("~o~Arena War Wheel:~s~ " + std::to_string(v) + " Arena Points"); AwCareerCheck(); }
    else if (p == 6) {   // the tee: yours from now on, and on you (the wardrobe keeps it)
        AcidSet("arena_tees", AwTeesWon() | 1 << g_aw.wheelTee);
        if (AwTeeWear(g_aw.wheelTee) && LO().adoptOutfit) LO().adoptOutfit();   // (the character's outfit with LocalOnline)
        Notify("~o~Arena War Wheel:~s~ " + AwTeeName(g_aw.wheelTee) + ". It is in your wardrobe (Arena Tees).");
        v = g_aw.wheelTee;
    }
    Log("arena wheel: %s %d (segment %d, spin %d)", AW_WHEEL_NAMES[p], v, g_aw.wheelSeg, g_aw.wheelSpins);
}
static void AwPartnerRemove() {
    RemoveBlip(g_aw.partnerBlip);
    if (Exists(g_aw.partnerPed)) DeleteEntity(g_aw.partnerPed);
    if (Exists(g_aw.partnerVeh)) DeleteEntity(g_aw.partnerVeh);
    g_aw.partnerPed = g_aw.partnerVeh = 0;
}
static void AwPlacePlayer();
static void AwTagOut(bool wrecked) {   // you go up to the box, your partner comes in at the tag zone
    if (Exists(g_aw.myVeh) && !wrecked) { g_aw.boxBody = N<float>(N_GET_VEHICLE_BODY_HEALTH, g_aw.myVeh); g_aw.boxEngine = N<float>(N_GET_VEHICLE_ENGINE_HEALTH, g_aw.myVeh); }
    else { g_aw.boxBody = 250.f; g_aw.boxEngine = 250.f; }
    if (Exists(g_aw.myVeh)) { N(N_SET_ENTITY_COORDS, Me(), AW_CENTRE.x, AW_CENTRE.y, g_aw.floorZ + 30.f, 0, 0, 0, 0); DeleteEntity(g_aw.myVeh); g_aw.myVeh = 0; }
    int me = Me();
    N(N_SET_ENTITY_COORDS, me, AW_CENTRE.x, AW_CENTRE.y - 55.f, g_aw.floorZ + 44.f, 0, 0, 0, 0);
    N(N_FREEZE_ENTITY_POSITION, me, 1); N(N_SET_ENTITY_VISIBLE, me, 0, 0); N(N_SET_ENTITY_COLLISION, me, 0, 0); N(N_SET_ENTITY_INVINCIBLE, me, 1);
    g_aw.inBox = true; g_aw.boxSince = Now();
    if (g_aw.solo) {   // (online your partner is another player, or you have none)
        AwBot p; p.team = 1;
        AwSpawnBot(p);
        g_aw.partnerVeh = p.veh; g_aw.partnerPed = p.ped; g_aw.partnerBlip = p.blip;
        Vec3 t = g_aw.tagZone;
        if (Exists(p.veh)) { N(N_SET_ENTITY_COORDS, p.veh, t.x, t.y, t.z + 0.5f, 0, 0, 0, 0); N(N_SET_ENTITY_INVINCIBLE, p.veh, 0); }
    }
    AwBoxCam(true);
    for (auto &b : g_aw.botList) b.retaskAt = 0;
    if (!g_aw.solo && g_aw.partner.empty()) Notify("~b~In the box:~s~ your car is being repaired.");
    else Notify(wrecked ? "~r~Wrecked.~s~ Your partner is in; you're in the box." : "~b~Tagged out.~s~ Your partner is in the arena.");
}
static void AwTagIn() {   // back in at the tag zone, the car repaired as far as the box got it
    AwGadgetEnd(); AwWheelRelease();
    AwPartnerRemove();
    int me = Me();
    N(N_FREEZE_ENTITY_POSITION, me, 0); N(N_SET_ENTITY_VISIBLE, me, 1, 0); N(N_SET_ENTITY_COLLISION, me, 1, 1); N(N_SET_ENTITY_INVINCIBLE, me, 0);
    AwBoxCam(false);
    g_aw.inBox = false;
    AwPlacePlayer();
    Vec3 t = g_aw.tagZone;
    if (Exists(g_aw.myVeh)) {
        N(N_SET_ENTITY_COORDS, g_aw.myVeh, t.x, t.y, t.z + 0.6f, 0, 0, 0, 0);
        float up = std::min(1000.f, std::max(g_aw.boxBody, 250.f) + (Now() - g_aw.boxSince) / 1000.f * 25.f);
        up = std::min(up, 750.f);   // "repaired to a limited extent"
        N(N_SET_VEHICLE_BODY_HEALTH, g_aw.myVeh, up); N(N_SET_VEHICLE_ENGINE_HEALTH, g_aw.myVeh, std::max(up, g_aw.boxEngine));
    }
    for (auto &b : g_aw.botList) b.retaskAt = 0;
    Notify("~b~Tagged in.");
}
static bool AwTeamsLeft() { for (auto &b : g_aw.botList) if (!b.out && b.team != 1) return true; return false; }
static int AwTeamsAlive() {   // the other teams still in: a bot is a team; online the players of a side are one
    std::set<int> sides; int n = 0;
    for (auto &b : g_aw.botList) if (!b.out && b.team != 1) { if (AwRemote(b)) sides.insert(b.side); else ++n; }
    return n + (int)sides.size();
}
// In the box nothing touches you: after a wreck that killed you, LocalOnline's respawn puts YOU back where you died and
// makes you mortal again, so you stood unseen on the arena's floor, and a mine set off from the Trap Cam beside you
// killed you (2026-11-13)
static void AwBoxHold() {
    int me = Me();
    if (Dead(me) || g_vip.active) return;   // (at the VIP box's wheel you are seen)
    // (unseen and untouchable wherever you are in the arena: the view is the box's camera. Moving you back up every frame
    // fought LocalOnline, which undoes any jump of over 40 m for a few seconds after a respawn. Only from outside the arena.)
    Vec3 mp = Pos(me);
    if (std::hypot(mp.x - AW_CENTRE.x, mp.y - AW_CENTRE.y) > 150.f || mp.z < g_aw.floorZ - 30.f) {   // (or fallen out below it)
        static int at = 0;
        if (Now() >= at) { at = Now() + 1000; N(N_CLEAR_PED_TASKS_IMMEDIATELY, me); N(N_SET_ENTITY_COORDS, me, AW_CENTRE.x, AW_CENTRE.y - 55.f, g_aw.floorZ + 44.f, 0, 0, 0, 0); Log("arena: back up to the box"); }
    }
    N(N_FREEZE_ENTITY_POSITION, me, 1); N(N_SET_ENTITY_VISIBLE, me, 0, 0); N(N_SET_ENTITY_COLLISION, me, 0, 0); N(N_SET_ENTITY_INVINCIBLE, me, 1);
}
static void AwBoxEnter() {   // up to the box with no partner coming in: out of the event (online), watching
    int me = Me();
    N(N_CLEAR_PED_TASKS_IMMEDIATELY, me);   // (a fall or a ragdoll goes on through the box once its collision is off)
    if (Exists(g_aw.myVeh)) { N(N_SET_ENTITY_COORDS, me, AW_CENTRE.x, AW_CENTRE.y, g_aw.floorZ + 30.f, 0, 0, 0, 0); DeleteEntity(g_aw.myVeh); g_aw.myVeh = 0; }
    N(N_SET_ENTITY_COORDS, me, AW_CENTRE.x, AW_CENTRE.y - 55.f, g_aw.floorZ + 44.f, 0, 0, 0, 0);
    N(N_FREEZE_ENTITY_POSITION, me, 1); N(N_SET_ENTITY_VISIBLE, me, 0, 0); N(N_SET_ENTITY_COLLISION, me, 0, 0); N(N_SET_ENTITY_INVINCIBLE, me, 1);
    g_aw.inBox = true; g_aw.boxSince = Now();
    AwBoxCam(true);
}
// Tag Team between players: with four or more, pairs (one in the arena, one in the box; the one in the arena tags the
// other in at the tag zone, and a wreck brings the other in by itself); with fewer everyone is alone, two lives each, and
// the tag zone is a repair stop (10 s in the box).
static void AwTagTeamOnline() {
    Vec3 t = g_aw.tagZone;
    N(N_DRAW_MARKER, 1, t.x, t.y, t.z - 1.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 8.f, 8.f, 1.f, 60, 140, 255, 120, 0, 0, 2, 0, 0, 0, 0);
    if (!AwTeamsLeft()) { if (!g_aw.myOut && g_aw.endAt - Now() > 3000) Shard("~g~LAST TEAM STANDING", "Every other team is out."); g_aw.endAt = std::min(g_aw.endAt, Now() + 3000); return; }
    if (g_aw.myOut) return;
    int pw = AwWho(g_aw.partner);
    AwBot *pb = pw >= 0 ? &g_aw.botList[(size_t)pw] : nullptr;
    if (g_aw.inBox) {
        if (g_aw.gadget || g_aw.wheelUntil) return;   // (the wheel, a gadget's turn: their own keys)
        if (pb && !pb->out) {
            if (g_aw.boxCam && g_aw.trapCam < 0 && !g_vip.active && !g_awRwCam && Exists(pb->veh)) N(N_POINT_CAM_AT_ENTITY, g_aw.boxCam, pb->veh, 0.f, 0.f, 0.f, 1);
            Help("In the box: ~b~" + pb->name + "~s~ is in the arena and tags you in at the tag zone.");
        } else {
            int left = 10 - (Now() - g_aw.boxSince) / 1000;
            if (left > 0) Help("In the box: your car is being repaired. Back in in " + std::to_string(left) + " s.");
            else { Help("Press ~INPUT_CONTEXT~ to go back in."); if (JustPressed(51)) AwTagIn(); }
        }
        return;
    }
    if (Exists(g_aw.myVeh) && Dist(Pos(g_aw.myVeh), t) < 5.f) {
        if (pb && !pb->out) {
            if (pb->inBox) {
                Help("Press ~INPUT_CONTEXT~ to tag out: ~b~" + pb->name + "~s~ comes in.");
                if (JustPressed(51)) { AwSend("awe", "tag|" + pb->name + "|" + AwMyName()); AwTagOut(false); }
            }
        } else {
            Help("Press ~INPUT_CONTEXT~ for the box: your car is repaired there.");
            if (JustPressed(51)) AwTagOut(false);
        }
    }
}
static void AwTagTeamTick() {
    if (!g_aw.solo) { AwTagTeamOnline(); return; }
    Vec3 t = g_aw.tagZone;
    N(N_DRAW_MARKER, 1, t.x, t.y, t.z - 1.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 8.f, 8.f, 1.f, 60, 140, 255, 120, 0, 0, 2, 0, 0, 0, 0);
    if (!AwTeamsLeft()) { Shard("~g~LAST TEAM STANDING", "Every other team is out."); g_aw.endAt = std::min(g_aw.endAt, Now() + 3000); return; }
    if (g_aw.inBox) {
        if (g_aw.boxCam && g_aw.trapCam < 0 && !g_vip.active && !g_awRwCam && Exists(g_aw.partnerVeh)) N(N_POINT_CAM_AT_ENTITY, g_aw.boxCam, g_aw.partnerVeh, 0.f, 0.f, 0.f, 1);
        static int partnerTaskAt = 0;   // your partner goes for the nearest of the other teams
        if (Exists(g_aw.partnerPed) && Exists(g_aw.partnerVeh) && Now() >= partnerTaskAt) {
            int target = 0; float best = 1e9f;
            for (auto &b : g_aw.botList) if (!b.out && Exists(b.ped) && !Dead(b.ped)) { float d = Dist(Pos(b.veh), Pos(g_aw.partnerVeh)); if (d < best) { best = d; target = b.ped; } }
            if (target) N(N_TASK_VEHICLE_MISSION_PED_TARGET, g_aw.partnerPed, g_aw.partnerVeh, target, 6, 32.f, 786469, 3.f, 1.f, 1);
            partnerTaskAt = Now() + 1500;
        }
        bool pdown = !Exists(g_aw.partnerVeh) || Dead(g_aw.partnerVeh) || !Exists(g_aw.partnerPed) || Dead(g_aw.partnerPed) || !NB(N<int>(N_IS_VEHICLE_DRIVEABLE, g_aw.partnerVeh, 0));
        if (pdown) {   // your partner got wrecked: a life gone, you're back in (or your team is out)
            if (Exists(g_aw.partnerVeh)) N(N_EXPLODE_VEHICLE, g_aw.partnerVeh, 1, 0);
            if (--g_aw.myLives <= 0) { Shard("~r~YOUR TEAM IS OUT", ""); g_aw.myOut = true; g_aw.endAt = std::min(g_aw.endAt, Now() + 3000); return; }
            AwTagIn();
            return;
        }
        if (g_aw.gadget || g_aw.wheelUntil) return;   // (the wheel, a gadget's turn: their own keys)
        int left = 10 - (Now() - g_aw.boxSince) / 1000;
        if (left > 0) Help("In the box: your car is being repaired. Tag back in in " + std::to_string(left) + " s.");
        else { Help("Press ~INPUT_CONTEXT~ to tag back in."); if (JustPressed(51)) AwTagIn(); }
        return;
    }
    if (Exists(g_aw.myVeh) && Dist(Pos(g_aw.myVeh), t) < 5.f) {
        Help("Press ~INPUT_CONTEXT~ to tag out: your partner comes in.");
        if (JustPressed(51)) AwTagOut(false);
    }
}

// ---- Bomb Ball
static uint32_t AwBallModel() {
    static const char *const M[] = {"xs_prop_arena_bomb_l", "stt_prop_stunt_soccer_lball",   // Arena War's own bomb ball first (4 m across)
                                     "stt_prop_stunt_soccer_ball", "stt_prop_stunt_soccer_sball", "prop_beach_ball_01"};
    for (const char *m : M) if (NB(N<int>(N_IS_MODEL_VALID, Joaat(m)))) return Joaat(m);
    return 0;
}
static void AwBallReset() {
    if (Exists(g_aw.ball)) DeleteEntity(g_aw.ball);
    RemoveBlip(g_aw.ballBlip);
    uint32_t m = AwBallModel();
    if (!m || !LoadModel(m)) { Log("arena: no ball model"); return; }
    Vec3 c = V3((g_aw.goalMine.x + g_aw.goalBots.x) / 2.f, (g_aw.goalMine.y + g_aw.goalBots.y) / 2.f, 0.f);
    float z = AwSurfaceNear(c.x, c.y, g_aw.floorZ, 12.f);
    c.z = (z > -999.f ? z : g_aw.floorZ) + 3.f;
    g_aw.ball = N<int>(N_CREATE_OBJECT, m, c.x, c.y, c.z, 0, 1, 1);
    N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m);
    N(N_SET_ENTITY_DYNAMIC, g_aw.ball, 1); N(N_ACTIVATE_PHYSICS, g_aw.ball);
    N(N_SET_ENTITY_VELOCITY, g_aw.ball, 0.f, 0.f, -0.1f);
    g_aw.ballBlip = N<int>(N_ADD_BLIP_FOR_ENTITY, g_aw.ball);
    N(N_SET_BLIP_COLOUR, g_aw.ballBlip, 5);
    g_aw.roundEnds = Now() + 60000;
    for (auto &b : g_aw.botList) b.retaskAt = 0;
}
static void AwBombBallSetup() {
    float h = 0.f;
    std::vector<Vec3> pts;
    for (int i = 0; i < 25; ++i) pts.push_back(AwSpawnPoint(h));
    g_aw.goalMine = pts[0]; g_aw.goalBots = pts[1];
    for (size_t i = 0; i < pts.size(); ++i)
        for (size_t j = i + 1; j < pts.size(); ++j)
            if (Dist(pts[i], pts[j]) > Dist(g_aw.goalMine, g_aw.goalBots)) { g_aw.goalMine = pts[i]; g_aw.goalBots = pts[j]; }
    if (Dist(g_aw.goalMine, g_aw.goalBots) < 30.f) {   // no open floor found: across the middle
        g_aw.goalMine = V3(AW_CENTRE.x - 35.f, AW_CENTRE.y, g_aw.floorZ + 1.f); g_aw.goalBots = V3(AW_CENTRE.x + 35.f, AW_CENTRE.y, g_aw.floorZ + 1.f);
    }
    g_aw.myBaseBlip = CoordBlip(g_aw.goalMine, 38, 3, "Your Goal", false);
    g_aw.botBaseBlip = CoordBlip(g_aw.goalBots, 38, 1, "Enemy Goal", false);
    AwBallReset();
}
static void AwBallNew() {   // a new ball in the middle; online the host's, and the others are told
    AwBallReset();
    if (!g_aw.solo) { g_aw.ballOwner = AwMyName(); AwSend("awe", "r|60000|" + AwMyName()); }
}
static void AwBallScored(bool mine, int pts, Vec3 bp) {   // a goal (3) or the round's timer (1): the ball goes off
    N(N_ADD_EXPLOSION, bp.x, bp.y, bp.z, 9, 1.f, 1, 0, 1.f, 0);
    if (Exists(g_aw.ball)) DeleteEntity(g_aw.ball);
    RemoveBlip(g_aw.ballBlip);
    if (mine) g_aw.score += pts; else g_aw.botScore += pts;
    std::string sc = std::to_string(g_aw.score) + " - " + std::to_string(g_aw.botScore);
    if (pts >= 3) { Shard(mine ? "~b~GOAL!" : "~r~THEY SCORED", sc); if (mine) Sound("CHECKPOINT_PERFECT", "HUD_MINI_GAME_SOUNDSET"); }
    else Shard(mine ? "~b~ROUND WON" : "~r~ROUND LOST", mine ? "The ball went off in their half." : "The ball went off in your half.");
    g_aw.goalAt = Now() + 4000;
}
// online: the ball is simulated by one game at a time, its owner's (the player nearest to it claims it), which sends where
// it is and how it moves 8 times a second ("awk"); the others move theirs there
static void AwBallSync() {
    if (!Exists(g_aw.ball)) return;
    const std::string &me = AwMyName();
    Vec3 bp = Pos(g_aw.ball);
    if (g_aw.ballOwner != me && Exists(g_aw.myVeh) && Now() - g_aw.ballClaimAt > 600) {
        float mine = Dist(Pos(g_aw.myVeh), bp);
        int o = AwWho(g_aw.ballOwner);
        float theirs = o >= 0 && Exists(g_aw.botList[(size_t)o].veh) ? Dist(Pos(g_aw.botList[(size_t)o].veh), bp) : 1e9f;
        if (mine < 8.f && mine + 2.f < theirs) { g_aw.ballClaimAt = Now(); g_aw.ballOwner = me; AwClaim('k', me, bp, 0); }
    }
    if (g_aw.ballOwner == me && Now() >= g_aw.ballSendAt) {
        g_aw.ballSendAt = Now() + 125;
        Vec3 v = N<Vec3>(N_GET_ENTITY_VELOCITY, g_aw.ball);
        char b[64]; std::snprintf(b, sizeof b, "|%d,%d,%d", (int)std::lround(v.x * 10.f), (int)std::lround(v.y * 10.f), (int)std::lround(v.z * 10.f));
        AwSend("awk", AwPt(bp) + b);
    }
}
static void AwBombBallTick() {
    bool on = !g_aw.solo, mine = !on || g_aw.host;   // online the host's game keeps the rounds and the goals
    for (Vec3 b : {g_aw.goalMine, g_aw.goalBots}) {
        bool own = b.x == g_aw.goalMine.x && b.y == g_aw.goalMine.y;
        N(N_DRAW_MARKER, 1, b.x, b.y, b.z - 1.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 12.f, 12.f, 1.5f, own ? 60 : 230, own ? 140 : 40, own ? 255 : 40, 120, 0, 0, 2, 0, 0, 0, 0);
    }
    if (g_aw.goalAt) {
        if (Now() < g_aw.goalAt) return;
        g_aw.goalAt = 0;
        if (mine) AwBallNew();
        return;
    }
    if (!Exists(g_aw.ball)) { if (mine) AwBallNew(); return; }
    if (on) AwBallSync();
    if (!mine) return;
    Vec3 bp = Pos(g_aw.ball);
    if (bp.z < g_aw.floorZ - 8.f || std::hypot(bp.x - AW_CENTRE.x, bp.y - AW_CENTRE.y) > 150.f) { AwBallNew(); return; }   // lost: back in the middle
    auto goalIn = [&](Vec3 g) { return std::hypot(bp.x - g.x, bp.y - g.y) < 7.f && std::fabs(bp.z - g.z) < 7.f; };
    bool inBots = goalIn(g_aw.goalBots), inMine = goalIn(g_aw.goalMine);
    if (inBots || inMine) {   // a goal: the ball goes off, 3 points
        if (on) AwSend("awe", "G|" + std::to_string(inBots ? g_aw.side : 1 - g_aw.side) + "|3|" + AwMyName());
        AwBallScored(inBots, 3, bp);
        return;
    }
    if (Now() >= g_aw.roundEnds) {   // the round's timer: whoever has the ball in the other half gets the point
        float ax = g_aw.goalBots.x - g_aw.goalMine.x, ay = g_aw.goalBots.y - g_aw.goalMine.y, l2 = std::max(1.f, ax * ax + ay * ay);
        float t = ((bp.x - g_aw.goalMine.x) * ax + (bp.y - g_aw.goalMine.y) * ay) / l2;
        if (on) AwSend("awe", "G|" + std::to_string(t > 0.5f ? g_aw.side : 1 - g_aw.side) + "|1|" + AwMyName());
        AwBallScored(t > 0.5f, 1, bp);
    }
}

// ---- Buzzer Beater
static bool AwBuzzerCps() {   // three of the checkpoints out at a time (true: the list changed)
    bool changed = false;
    while (g_aw.bbCps.size() < 3 && g_aw.cps.size() > 3) {
        int k = Rand((int)g_aw.cps.size());
        if (std::find(g_aw.bbCps.begin(), g_aw.bbCps.end(), k) == g_aw.bbCps.end()) { g_aw.bbCps.push_back(k); changed = true; }
    }
    return changed;
}
static void AwBuzzerList(unsigned to = 0) { std::string t; for (int k : g_aw.bbCps) t += std::to_string(k) + ","; AwSend("awb", t, to); }
static int AwAliveBots() { int n = 0; for (auto &b : g_aw.botList) if (!b.out) ++n; return n; }
static void AwBuzzerTick() {
    int now = Now(), dt = g_aw.lastTick ? now - g_aw.lastTick : 0;
    g_aw.lastTick = now;
    bool on = !g_aw.solo;
    if (!on || g_aw.host) { if (AwBuzzerCps() && on) AwBuzzerList(); }   // online the host puts them out and says which
    for (auto &b : g_aw.botList) {
        if (b.out) continue;
        if (AwRemote(b)) { b.timeMs = std::max(0, b.timeMs - dt); continue; }   // another player: its own game says when it is out
        b.timeMs -= dt;
        if (b.timeMs <= 0) {   // its time's up: out
            if (Exists(b.veh)) N(N_EXPLODE_VEHICLE, b.veh, 1, 0);
            Wait(0); AwRemoveBot(b); b.out = true;
            Notify("~g~A bot ran out of time.~s~ " + std::to_string(AwAliveBots()) + " left.");
            continue;
        }
        for (size_t k = 0; k < g_aw.bbCps.size(); ++k) {
            Vec3 c = g_aw.cps[(size_t)g_aw.bbCps[k]];
            if (Exists(b.veh) && std::hypot(Pos(b.veh).x - c.x, Pos(b.veh).y - c.y) < 9.f) { b.timeMs += 10000; g_aw.bbCps.erase(g_aw.bbCps.begin() + (long)k); b.retaskAt = 0; break; }
        }
    }
    if (g_aw.myOut) { if (on && AwAliveBots() <= 1) g_aw.endAt = std::min(g_aw.endAt, now + 3000); return; }   // online the event goes on until one is left
    g_aw.myTime -= dt;
    Vec3 mp = Pos(Me());
    for (size_t k = 0; k < g_aw.bbCps.size(); ++k) {
        int idx = g_aw.bbCps[k];
        if (idx < 0 || idx >= (int)g_aw.cps.size()) continue;
        Vec3 c = g_aw.cps[(size_t)idx];
        N(N_DRAW_MARKER, 1, c.x, c.y, c.z - 1.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 8.f, 8.f, 5.f, 255, 140, 0, 120, 0, 0, 2, 0, 0, 0, 0);
        if (std::hypot(mp.x - c.x, mp.y - c.y) < 9.f && std::fabs(mp.z - c.z) < 8.f) {
            g_aw.myTime += 10000; g_aw.bbCps.erase(g_aw.bbCps.begin() + (long)k);
            if (on) { g_aw.bbTaken[idx] = now; AwSend("awe", "bbt|" + std::to_string(idx) + "|" + AwMyName()); }   // gone for everyone
            Notify("~g~+10 s~s~  Checkpoint"); Sound("CHECKPOINT_NORMAL", "HUD_MINI_GAME_SOUNDSET");
            break;
        }
    }
    if (Exists(g_aw.myVeh)) {   // a stunt: over 1.5 s in the air
        bool air = NB(N<int>(N_IS_ENTITY_IN_AIR, g_aw.myVeh));
        if (air && !g_aw.airSince) g_aw.airSince = now;
        if (!air && g_aw.airSince) { if (now - g_aw.airSince > 1500) { g_aw.myTime += 5000; Notify("~g~+5 s~s~  Stunt"); } g_aw.airSince = 0; }
    }
    if (g_aw.myTime <= 0) {
        g_aw.myTime = 0; g_aw.myOut = true; g_aw.outAt = now;
        if (Exists(g_aw.myVeh)) N(N_EXPLODE_VEHICLE, g_aw.myVeh, 1, 0);
        g_aw.myPlace = AwAliveBots() + 1;
        Shard("~r~OUT OF TIME", Ordinal(g_aw.myPlace));
        if (!on || AwAliveBots() <= 1) g_aw.endAt = std::min(g_aw.endAt, now + 3000);
    } else if (!AwAliveBots()) {
        g_aw.myPlace = 1;
        if (g_aw.endAt - now > 3000) Shard("~g~LAST ONE STANDING", "Buzzer Beater");
        g_aw.endAt = std::min(g_aw.endAt, now + 3000);
    }
}

// ---- start and end
// the event laid out on the floor: the checkpoints, the mode's places, the traps (alone, or the host's online)
static void AwMakeLayout() {
    if (g_aw.mode == AWM_GAMESMASTERS || g_aw.mode == AWM_WRECKIT || g_aw.mode == AWM_BUZZER) {   // eight checkpoints across the floor, in a loop
        g_aw.cps.clear();
        for (int t = 0; t < 120 && g_aw.cps.size() < 8; ++t) {   // spread out: 20 m from the others, then 14, then 9 on a crowded map (only 3 fitted at 20 m on Apocalypse 1)
            float h2 = 0.f; Vec3 c = AwSpawnPoint(h2);
            float gap = t < 40 ? 20.f : t < 80 ? 14.f : 9.f;
            bool tooNear = false;
            for (const Vec3 &o : g_aw.cps) tooNear = tooNear || Dist(c, o) < gap;
            if (!tooNear) g_aw.cps.push_back(c);
        }
        if (g_aw.cps.size() < 3) {   // no open floor found: a ring around the centre
            g_aw.cps.clear();
            float gz = g_aw.floorZ;
            for (int i = 0; i < 6; ++i) { float a = i * 1.0472f; g_aw.cps.push_back(V3(AW_CENTRE.x + std::cos(a) * 28.f, AW_CENTRE.y + std::sin(a) * 28.f, gz + 1.f)); }
        }
    }
    if (g_aw.mode == AWM_FLAGWAR) AwFlagSetup();
    if (g_aw.mode == AWM_WRECKIT) {   // the track and the start grid
        AwWreckItSetup();
        AwGridPlace(g_aw.myVeh, g_aw.solo ? 0 : g_aw.rosterIdx);
        if (g_aw.solo) for (size_t i = 0; i < g_aw.botList.size(); ++i) AwGridPlace(g_aw.botList[i].veh, (int)i + 1);
    }
    if (g_aw.mode == AWM_TAGTEAM) { float th = 0.f; g_aw.tagZone = AwSpawnPoint(th); g_aw.myBaseBlip = CoordBlip(g_aw.tagZone, 1, 3, "Tag Zone", false); }
    if (g_aw.mode == AWM_BOMBBALL) AwBombBallSetup();
    if (g_aw.mode == AWM_BUZZER) { g_aw.myTime = 60000; g_aw.lastTick = 0; }
    AwTrapsSpawn();
}
// the host's layout to the others ("awl" checkpoints, "awt" traps six at a time, "awp" the pit, the tag zone and the two
// sides' bases / goals, then what is out: Buzzer Beater's checkpoints, the flag, the ball); to one member when it asks again
static void AwSendLayout(unsigned to, bool first) {
    if (!g_aw.cps.empty()) { std::string t = std::to_string(g_aw.mode) + "|"; for (auto &c : g_aw.cps) t += AwPt(c) + ";"; AwSend("awl", t, to); }
    for (size_t at = 0; at < g_aw.trapList.size(); at += 6) {
        std::string t = std::to_string(at) + "|";
        for (size_t k = at; k < g_aw.trapList.size() && k < at + 6; ++k) t += std::to_string(g_aw.trapList[k].kind) + "," + AwPt(g_aw.trapList[k].p) + ";";
        AwSend("awt", t, to);
    }
    Vec3 A = g_aw.mode == AWM_FLAGWAR ? g_aw.myBase : g_aw.goalMine, B = g_aw.mode == AWM_FLAGWAR ? g_aw.botBase : g_aw.goalBots;   // the host's side is 0
    AwSend("awp", AwPt(g_aw.pit) + ";" + AwPt(g_aw.tagZone) + ";" + AwPt(A) + ";" + AwPt(B), to);
    if (g_aw.mode == AWM_BUZZER) AwBuzzerList(to);
    if (g_aw.mode == AWM_FLAGWAR && first) AwClaim('g', "", g_aw.flag, 0);
    else if (!first && !g_aw.objText.empty()) AwSend("awo", g_aw.objText, to);
    if (g_aw.mode == AWM_BOMBBALL && Exists(g_aw.ball)) {
        if (first) g_aw.ballOwner = AwMyName();
        AwSend("awe", "r|" + std::to_string(std::max(1000, g_aw.roundEnds - Now())) + "|" + g_aw.ballOwner, to);
    }
    Log("arena: layout sent (%d checkpoints, %d traps)%s", (int)g_aw.cps.size(), (int)g_aw.trapList.size(), to ? " again" : "");
}
// a member: the host's layout is here (its points arrive last)
static void AwLayoutApply() {
    if (g_aw.layout) return;
    g_aw.layout = true;
    bool a = g_aw.side == 0;   // the host's side is 0: A is its base / goal
    if (g_aw.mode == AWM_FLAGWAR) {
        g_aw.myBase = a ? g_aw.ptA : g_aw.ptB; g_aw.botBase = a ? g_aw.ptB : g_aw.ptA;
        g_aw.myBaseBlip = CoordBlip(g_aw.myBase, 38, 3, "Your Base", false);
        g_aw.botBaseBlip = CoordBlip(g_aw.botBase, 38, 1, "Enemy Base", false);
    }
    if (g_aw.mode == AWM_WRECKIT) {
        g_aw.myBaseBlip = CoordBlip(g_aw.pit, 446, 2, "Pit Stop", false);
        if (g_aw.score == 0 && Exists(g_aw.myVeh) && Now() - g_aw.startAt < 3000) AwGridPlace(g_aw.myVeh, g_aw.rosterIdx);
    }
    if (g_aw.mode == AWM_TAGTEAM) g_aw.myBaseBlip = CoordBlip(g_aw.tagZone, 1, 3, "Tag Zone", false);
    if (g_aw.mode == AWM_BOMBBALL) {
        g_aw.goalMine = a ? g_aw.ptA : g_aw.ptB; g_aw.goalBots = a ? g_aw.ptB : g_aw.ptA;
        g_aw.myBaseBlip = CoordBlip(g_aw.goalMine, 38, 3, "Your Goal", false);
        g_aw.botBaseBlip = CoordBlip(g_aw.goalBots, 38, 1, "Enemy Goal", false);
    }
    Log("arena: the host's layout is here: %d checkpoints, %d traps, side %d", (int)g_aw.cps.size(), (int)g_aw.trapList.size(), g_aw.side);
}
static void AwBegin(int startsInMs) {
    g_aw.phase = AWP_COUNTDOWN;
    g_aw.startAt = Now() + std::max(2000, startsInMs);
    g_aw.endAt = g_aw.startAt + g_aw.minutes * 60000;
    g_aw.back = Pos(Me()); g_aw.backH = N<float>(N_GET_ENTITY_HEADING, Me());
    g_aw.kills = g_aw.deaths = 0;
    if (!g_aw.solo) { g_awScores.clear(); AwPeersTick(true); }   // who plays, and on which side
    JobSkyUp();
    if (InAnyVehicle()) N(N_SET_ENTITY_COORDS, Me(), g_aw.back.x, g_aw.back.y, g_aw.back.z + 1.f, 0, 0, 0, 0);
    N(N_SET_ENTITY_COORDS, Me(), AW_CENTRE.x, AW_CENTRE.y, 150.f, 0, 0, 0, 0);
    N(N_FREEZE_ENTITY_POSITION, Me(), 1);
    g_aw.interior = AwLoadArena(g_aw.theme, g_aw.map, g_aw.light);
    N(N_REQUEST_COLLISION_AT_COORD, AW_CENTRE.x, AW_CENTRE.y, 120.f);
    for (int i = 0; i < 40; ++i) { AwForceRoom(); Wait(50); }
    // the map's collision first: probing before it is there finds no surface at all (every spawn then fell back to the
    // middle: Bomb Ball's two goals on one spot, a goal every 4 s). While Online's flight up (JobSkyUp, since the job
    // sessions of 2026-10-24) is on, nothing streams around you: it lands first, on black, then the floor is probed, the
    // cars, bots and the mode's things placed, and the screen fades in (2026-11-07)
    N(N_SET_ENTITY_COORDS, Me(), AW_CENTRE.x, AW_CENTRE.y, 112.f, 0, 0, 0, 0);
    JobSkyDown();
    N(N_DO_SCREEN_FADE_OUT, 0);
    int t0 = Now();
    while (Now() - t0 < 10000 && AwRayDown(AW_CENTRE.x, AW_CENTRE.y, 170.f) < 92.f && AwRayDown(AW_CENTRE.x + 16.f, AW_CENTRE.y, 170.f) < 92.f) {
        N(N_REQUEST_COLLISION_AT_COORD, AW_CENTRE.x, AW_CENTRE.y, 110.f); AwForceRoom(); Wait(50);
    }
    if (AwRayDown(AW_CENTRE.x, AW_CENTRE.y, 170.f) < 92.f) {   // still nothing: why, then you down onto the floor and once more
        Vec3 mp = Pos(Me());
        Log("arena: no collision after %d ms: you at %.1f %.1f %.1f room 0x%08X interior %d (arena %d) ready %d switch %d sky %d vehicle %d",
            Now() - t0, mp.x, mp.y, mp.z, (unsigned)N<int>(N_GET_ROOM_KEY_FROM_ENTITY, Me()), N<int>(N_GET_INTERIOR_FROM_ENTITY, Me()), g_aw.interior,
            N<int>(N_IS_INTERIOR_READY, g_aw.interior), N<int>(N_IS_PLAYER_SWITCH_IN_PROGRESS), (int)g_jobSky, (int)InAnyVehicle());
        N(N_FREEZE_ENTITY_POSITION, Me(), 0);
        int t1 = Now();
        while (Now() - t1 < 10000 && AwRayDown(AW_CENTRE.x, AW_CENTRE.y, 170.f) < 92.f) { AwForceRoom(); N(N_REQUEST_COLLISION_AT_COORD, AW_CENTRE.x, AW_CENTRE.y, 110.f); Wait(50); }
        Log("arena: second try %d ms, you at %.1f", Now() - t1, Pos(Me()).z);
        N(N_FREEZE_ENTITY_POSITION, Me(), 1);
    }
    Log("arena: collision after %d ms", Now() - t0);
    g_aw.floorZ = AwFindFloor();
    // (one who only watches goes from where it hangs, frozen, straight up to the box: dropped onto the floor first, it was
    // still falling when the box took its collision away, and fell on through the arena to the sea, 2026-11-13)
    if (g_aw.viewer) AwBoxEnter();
    else { N(N_FREEZE_ENTITY_POSITION, Me(), 0); AwPlacePlayer(); }
    if (Exists(g_aw.myVeh)) N(N_FREEZE_ENTITY_POSITION, g_aw.myVeh, 1);
    if (g_aw.solo) g_aw.botList.assign(g_aw.bots, AwBot());   // (online the other players are in it already)
    if (g_aw.solo && g_aw.mode == AWM_BOMBBALL) for (size_t i = 0; i < g_aw.botList.size() / 2; ++i) g_aw.botList[i].team = 1;   // half of them on your side
    for (auto &b : g_aw.botList) { AwSpawnBot(b); if (!AwRemote(b) && Exists(b.veh)) N(N_FREEZE_ENTITY_POSITION, b.veh, 1); }
    g_aw.countdownMovie = N<int>(N_REQUEST_SCALEFORM_MOVIE, "COUNTDOWN");
    g_aw.lastCount = -1;
    if (g_aw.solo || g_aw.host) { AwMakeLayout(); g_aw.layout = true; if (!g_aw.solo) AwSendLayout(0, true); }   // online: the host's, sent to the others
    else { g_aw.layoutFrom = Now(); g_aw.layoutAskAt = Now() + 1500; }
    N(N_DO_SCREEN_FADE_IN, 600);
    if (g_aw.solo) {   // alone: the countdown once you have landed, the match as long as chosen
        int late = Now() + 3200 - g_aw.startAt;
        if (late > 0) { g_aw.startAt += late; g_aw.endAt += late; }
    }
    if (!g_aw.cps.empty()) Log("arena: %d checkpoints", (int)g_aw.cps.size());
    Shard("~o~ARENA WAR", std::string(AW_MODES[g_aw.mode].name) + " - " + AW_THEMES[g_aw.theme].name);
    Log("arena war: %s, %s map %d (floor %.1f), %s, %d min, %d bots, %d traps, %s", AW_MODES[g_aw.mode].name, AW_THEMES[g_aw.theme].name, g_aw.map + 1, g_aw.floorZ, AwModel(g_aw.theme, g_aw.veh).c_str(),
        g_aw.minutes, (int)g_aw.botList.size(), (int)g_aw.trapList.size(), g_aw.solo ? "solo" : "online");
    if (!g_aw.solo) Log("arena war online: %d players, you are %d (side %d)%s%s", (int)g_aw.roster.size(), g_aw.rosterIdx, g_aw.side, g_aw.partner.empty() ? "" : ", partner ", g_aw.partner.c_str());
    if (!g_aw.solo && g_aw.mode == AWM_TAGTEAM && !g_aw.partner.empty() && g_aw.rosterIdx % 2 == 1) AwTagOut(false);   // the second of a pair starts in the box
    if (g_aw.viewer) {   // only watching: in the box from the start
        AwStateTick(true);
        Notify("~b~Spectator:~s~ you watch this event from the box.");
        Log("arena war online: watching (%d contenders)", (int)g_aw.roster.size());
    }
}
static void AwCpClear() { if (g_aw.cpHandle) { N(N_DELETE_CHECKPOINT, g_aw.cpHandle); g_aw.cpHandle = 0; } RemoveBlip(g_aw.cpBlip); }
static void AwModesClear() {   // the new modes' things: the ball, the partner, the box camera
    AwGadgetEnd(); AwWheelRelease();
    if (Exists(g_aw.ball)) DeleteEntity(g_aw.ball);
    RemoveBlip(g_aw.ballBlip);
    AwPartnerRemove();
    if (g_aw.inBox) { int me = Me(); N(N_FREEZE_ENTITY_POSITION, me, 0); N(N_SET_ENTITY_VISIBLE, me, 1, 0); N(N_SET_ENTITY_COLLISION, me, 1, 1); N(N_SET_ENTITY_INVINCIBLE, me, 0); g_aw.inBox = false; }
    AwBoxCam(false);
}
static void AwCleanup() {
    if (LO().setRespawnPoint) LO().setRespawnPoint(0, 0, 0, 0, 0);
    AwCpClear(); AwFlagClear(); AwTrapsClear(); AwModesClear(); AwRemoteWheelEnd(); AwVipRelease();
    for (auto &b : g_aw.botList) AwRemoveBot(b);
    if (g_aw.countdownMovie) N(N_SET_SCALEFORM_MOVIE_AS_NO_LONGER_NEEDED, &g_aw.countdownMovie);
    JobSkyUp();
    if (InAnyVehicle()) N(N_SET_ENTITY_COORDS, Me(), g_aw.back.x, g_aw.back.y, g_aw.back.z + 1.f, 0, 0, 0, 0);
    if (Exists(g_aw.myVeh)) DeleteEntity(g_aw.myVeh);
    N(N_CLEAR_ROOM_FOR_ENTITY, Me());
    Vec3 b = g_aw.back; float h = g_aw.backH;
    g_aw = AwRun();
    Teleport(b.x, b.y, b.z, h);
    JobSkyDown();
}
static int AwApGet() { return AcidGet("arena_ap"); }   // the Arena Points total (Gori's per-character custom store)
static void AwFinish() {
    if (g_aw.phase == AWP_RESULTS) return;
    if (LO().setRespawnPoint) LO().setRespawnPoint(0, 0, 0, 0, 0);
    if (!g_aw.solo) AwStateTick(true);   // the last word on my score
    g_aw.phase = AWP_RESULTS; g_aw.resultsUntil = Now() + 12000 + 9000;
    if (g_aw.mode == AWM_WRECKIT && !g_aw.myPlace) g_aw.myPlace = AwRacePlace();
    if (g_aw.mode == AWM_BUZZER && !g_aw.myPlace) { int better = 0; for (auto &b : g_aw.botList) if (!b.out && b.timeMs > g_aw.myTime) ++better; g_aw.myPlace = better + 1; }
    AwCpClear(); AwFlagClear(); AwTrapsClear(); AwModesClear();
    if (g_aw.viewer) {   // watched it: nothing earned but what the wheel gave
        Save();
        JobCelebrate(std::string("Arena War - ") + AW_MODES[g_aw.mode].name, 0, true, g_jobStartedAt ? Now() - g_jobStartedAt : 0, g_rp, 0, 0, "You watched from the spectator box");
        return;
    }
    int ap = 20 + 10 * g_aw.kills, cash = std::min(60000, 5000 + 1500 * g_aw.kills);
    std::string line = std::to_string(g_aw.kills) + " kills, " + std::to_string(g_aw.deaths) + " deaths";
    if (g_aw.mode == AWM_HOTBOMB) { ap = 20 + 15 * g_aw.score; cash = std::min(60000, 4000 + 2000 * g_aw.score); line = std::to_string(g_aw.score) + " rounds survived"; }
    if (g_aw.mode == AWM_MONSTERS) {
        ap = g_aw.deaths == 0 ? 80 : std::max(20, 60 - 10 * g_aw.deaths); cash = g_aw.deaths == 0 ? 16000 : std::max(4000, 12000 - 2000 * g_aw.deaths);
        line = g_aw.deaths == 0 ? "Survived in one piece!" : std::to_string(g_aw.deaths) + " times wrecked";
    }
    if (g_aw.mode == AWM_MONSTERS && !g_aw.solo && g_aw.side == 1) {   // online, in a monster truck
        ap = 20 + 15 * g_aw.kills; cash = std::min(60000, 4000 + 3000 * g_aw.kills); line = std::to_string(g_aw.kills) + " small cars wrecked";
    }
    if (g_aw.mode == AWM_GAMESMASTERS) { ap = 20 + 10 * g_aw.score; cash = std::min(60000, 2000 + 1500 * g_aw.score); line = std::to_string(g_aw.score) + " checkpoints"; }
    if (g_aw.mode == AWM_FLAGWAR) {
        bool won = g_aw.score > g_aw.botScore;
        ap = 20 + 15 * g_aw.score + (won ? 20 : 0); cash = std::min(60000, 3000 + 2500 * g_aw.score + (won ? 5000 : 0));
        line = std::string(won ? "You won " : g_aw.score == g_aw.botScore ? "A draw, " : g_aw.solo ? "The bots won " : "They won ") + std::to_string(g_aw.score) + " - " + std::to_string(g_aw.botScore);
    }
    int field = 1 + (int)g_aw.botList.size();
    if (g_aw.mode == AWM_WRECKIT || g_aw.mode == AWM_BUZZER) {   // by place
        int pl = std::max(1, g_aw.myPlace);
        ap = std::max(20, 70 - 10 * (pl - 1)) + (g_aw.mode == AWM_BUZZER ? 5 * g_aw.kills : 0);
        cash = std::max(4000, 16000 - 3000 * (pl - 1)) + (g_aw.mode == AWM_BUZZER ? 1000 * g_aw.kills : 0);
        line = Ordinal(pl) + " of " + std::to_string(field) + (g_aw.mode == AWM_BUZZER ? ", " + std::to_string(g_aw.kills) + " wrecks caused" : "");
    }
    if (g_aw.mode == AWM_TAGTEAM) {
        int better = 0, level = 0; for (auto &b : g_aw.botList) if (!b.out && b.team != 1) { if (b.lives > g_aw.myLives) ++better; else if (b.lives == g_aw.myLives) ++level; }
        bool won = !g_aw.myOut && better == 0 && level == 0, draw = !g_aw.myOut && better == 0 && level > 0;   // at the time limit: the most lives left
        ap = (won ? 60 : draw ? 40 : 25) + 10 * g_aw.kills; cash = std::min(60000, (won ? 15000 : draw ? 9000 : 5000) + 1500 * g_aw.kills);
        line = std::string(won ? "Your team won" : draw ? "A draw" : g_aw.myOut ? "Your team was knocked out" : "Your team lost") + ", " + std::to_string(g_aw.kills) + " wrecks";
        g_aw.score = won ? 1 : 0;
    }
    if (g_aw.mode == AWM_BOMBBALL) {
        bool won = g_aw.score > g_aw.botScore;
        ap = 20 + 10 * g_aw.score + (won ? 20 : 0); cash = std::min(60000, 3000 + 2000 * g_aw.score + (won ? 5000 : 0));
        line = std::string(won ? "You won " : g_aw.score == g_aw.botScore ? "A draw, " : g_aw.solo ? "The bots won " : "They won ") + std::to_string(g_aw.score) + " - " + std::to_string(g_aw.botScore);
    }
    AcidSet("arena_ap", AwApGet() + ap);
    AwCareerCheck();
    if (g_aw.solo) AddCash(cash);
    long long shown = cash;
    int pos = 0;
    if (!g_aw.solo) {   // between players the server pays, by position
        static const double share[8] = {1.0, 0.75, 0.6, 0.5, 0.4, 0.35, 0.3, 0.25};
        pos = AwOnlinePos();
        if (g_jobStartedAt && Now() - g_jobStartedAt < 60000) g_aw.noPay = true;   // the server pays nothing for a job passed within a minute of its start
        shown = pos && !g_aw.noPay ? (long long)(g_aw.payout * share[std::min(7, pos - 1)]) : 0;
    }
    int rpBefore = g_rp, rp = 300 + 50 * (g_aw.kills + g_aw.score);
    GiveRP(rp, nullptr);
    Save();
    bool lost = ((g_aw.mode == AWM_FLAGWAR || g_aw.mode == AWM_BOMBBALL) && g_aw.score < g_aw.botScore) || (g_aw.mode == AWM_TAGTEAM && !g_aw.score) ||
                ((g_aw.mode == AWM_WRECKIT || g_aw.mode == AWM_BUZZER) && g_aw.myPlace > 3);
    JobCelebrate(std::string("Arena War - ") + AW_MODES[g_aw.mode].name, g_aw.mode == AWM_WRECKIT || g_aw.mode == AWM_BUZZER ? g_aw.myPlace : pos, !lost, g_jobStartedAt ? Now() - g_jobStartedAt : 0, rpBefore, rp,
                 shown, line + "  +" + std::to_string(ap) + " AP");
}

// ---- host / join (online: Carnage a deathmatch job, kind 2; the other modes a scored event, kind 4; text "A|theme|map|light|minutes|vehicle|mode|traps")
static std::string AwText() {
    char b[96]; std::snprintf(b, sizeof b, "A|%d|%d|%d|%d|%d|%d|%d", g_aw.theme, g_aw.map, g_aw.light, g_aw.minutes, g_aw.veh, g_aw.mode, g_aw.traps ? 1 : 0);
    return b;
}
static void AwStart(bool online) {
    if (g_mActive || g_race.phase != RP_NONE || g_dm.phase != DP_NONE || g_sv.phase != SVP_NONE || g_aw.phase != AWP_NONE) { Notify("~r~Finish your race, deathmatch or job first."); return; }
    g_aw = AwRun();
    g_aw.theme = g_awSel[0]; g_aw.map = AwFixMap(g_aw.theme, g_awSel[1]); g_aw.light = g_awSel[2]; g_aw.veh = g_awSel[3];
    g_aw.bots = g_awSel[4] * 2; g_aw.minutes = AW_MINUTES[g_awSel[5]]; g_aw.host = true; g_aw.mode = g_awSel[6] % AWM_COUNT; g_aw.traps = g_awSel[7] != 0;
    if (g_aw.mode == AWM_HOTBOMB || g_aw.mode == AWM_MONSTERS || g_aw.mode == AWM_FLAGWAR || g_aw.mode == AWM_WRECKIT || g_aw.mode == AWM_BUZZER) g_aw.bots = std::max(g_aw.bots, 3);   // they need someone to play against
    if (g_aw.mode == AWM_TAGTEAM) g_aw.bots = std::max(g_aw.bots, 2);   // two teams at least against yours
    if (g_aw.mode == AWM_BOMBBALL) g_aw.bots = std::max(g_aw.bots, 4);  // two on your side, two against
    if (g_aw.mode == AWM_WRECKIT) g_aw.traps = true;                    // the track is booby-trapped
    if (!online || !LO().jobOpenKind || !CoopAvailable()) { g_aw.solo = true; AwBegin(4000); return; }
    g_aw.solo = false;
    g_aw.payout = 12000 * g_aw.minutes / 5;
    if (!LO().jobOpenKind((std::string("Arena War: ") + (g_aw.mode == AWM_CARNAGE ? AW_THEMES[g_aw.theme].name : AW_MODES[g_aw.mode].name)).c_str(), -376.f, -1862.f, 20.f, g_aw.payout, g_aw.mode == AWM_CARNAGE ? 2 : 4)) {
        Notify("~r~Could not open the Arena War lobby."); g_aw = AwRun(); return;
    }
    g_aw.phase = AWP_LOBBY;
    Wait(300);
    if (LO().jobUpdate) LO().jobUpdate(COOP_LOBBY, 0, -376.f, -1862.f, 20.f, AwText().c_str());
    if (!CoronaActive()) Notify("Arena War lobby open: other players join from ~b~Jobs~s~. Start it from the ~b~Arena War~s~ menu.");
}
static void AwHostStart() {
    if (!g_aw.host || g_aw.phase != AWP_LOBBY || !LO().jobUpdate) return;
    bool anyone = false;   // (a member who only watches is nobody to play against)
    for (auto &n : Split(g_coop.members, ',')) if (!n.empty() && !AwViewer(n)) anyone = true;
    if (g_aw.mode != AWM_CARNAGE && !anyone) {   // nobody joined to play: the event against bots
        LO().jobUpdate(COOP_CLOSED, 0, 0, 0, 0, "");
        Notify(g_coop.members.empty() ? "Nobody joined: the event is against bots." : "Only spectators joined: the event is against bots.");
        g_aw.solo = true; g_aw.phase = AWP_NONE;
        AwBegin(4000);
        return;
    }
    LO().jobUpdate(COOP_RUNNING, 0, -376.f, -1862.f, 20.f, AwText().c_str());
    g_aw.phase = AWP_NONE;   // AwFollowJob picks up the start time
}
static void AwFollowJob() {
    if (g_aw.phase != AWP_NONE || !g_coop.id || (g_coop.kind != 2 && g_coop.kind != 4)) return;
    if (g_coop.status != COOP_RUNNING || g_coop.startsIn <= 0 || g_coop.text.compare(0, 2, "A|")) return;
    std::vector<std::string> f;
    std::string cur;
    for (char c : g_coop.text + "|") { if (c == '|') { f.push_back(cur); cur.clear(); } else cur += c; }
    if (f.size() < 6) return;
    bool host = g_coop.hosting || g_coop.host == "you";
    g_aw = AwRun();
    g_aw.host = host; g_aw.solo = false; g_aw.jobId = g_coop.id;
    g_aw.theme = std::max(0, std::min(2, std::atoi(f[1].c_str())));
    g_aw.map = AwFixMap(g_aw.theme, std::max(0, std::atoi(f[2].c_str())));
    g_aw.light = std::max(0, std::min(NAW_LIGHTS - 1, std::atoi(f[3].c_str())));
    g_aw.minutes = std::max(1, std::atoi(f[4].c_str()));
    g_aw.veh = host ? std::max(0, std::min(NAW_VEHS - 1, std::atoi(f[5].c_str()))) : g_awSel[3];   // members drive their own pick
    g_aw.payout = g_coop.payout;
    g_aw.mode = f.size() > 6 ? std::max(0, std::min((int)AWM_COUNT - 1, std::atoi(f[6].c_str()))) : (int)AWM_CARNAGE;
    g_aw.traps = (f.size() > 7 && std::atoi(f[7].c_str()) != 0) || g_aw.mode == AWM_WRECKIT;
    if (!host && g_awWatch && AwCanWatch()) {   // I only watch it: out from the start, on nobody's side
        g_aw.viewer = true; g_aw.myOut = true; g_aw.side = -1; g_aw.rosterIdx = -1;
        AwViewerSet(AwMyName(), true);
        LO().sendPlayerMessage(0, "awv", (AwMyName() + "|1").c_str());
    }
    AwBegin((int)g_coop.startsIn);
}
// my word on whether I only watch the Arena War event I joined: every 2 s from its lobby on (and "I play after all" if I
// change my mind in the lobby)
static void AwWatchTick() {
    static int at = 0; static unsigned told = 0;
    bool member = g_coop.id && !(g_coop.hosting || g_coop.host == "you") && (g_coop.kind == 2 || g_coop.kind == 4) && g_coop.status <= COOP_RUNNING && !g_coop.text.compare(0, 2, "A|");
    if (!member || !AwCanWatch() || Now() < at) return;
    bool before = g_aw.phase == AWP_NONE || g_aw.phase == AWP_LOBBY;
    bool watch = before ? g_awWatch != 0 : g_aw.viewer;
    if (!watch && (!before || told != g_coop.id)) return;   // playing: nothing to say (unless I said I'd watch this one)
    at = Now() + 2000; told = watch ? g_coop.id : 0;
    AwViewerSet(AwMyName(), watch);
    LO().sendPlayerMessage(0, "awv", (AwMyName() + (watch ? "|1" : "|0")).c_str());
}

// ---- the bot modes' rules
static int AwHolderVeh() { return g_aw.bombHolder == -1 ? g_aw.myVeh : g_aw.bombHolder >= 0 && g_aw.bombHolder < (int)g_aw.botList.size() ? g_aw.botList[g_aw.bombHolder].veh : 0; }
static void AwGiveBomb(int who) {
    g_aw.bombHolder = who; g_aw.lastPass = Now();
    if (who == -1) { Notify("~r~You have the bomb!~s~ Ram someone to pass it on."); Sound("Out_Of_Area", "DLC_Lowrider_Relay_Race_Sounds"); }
    else {
        Sound("Bomb_Passed", "DLC_AW_Hot_Bomb_Sounds");
        if (who >= 0 && who < (int)g_aw.botList.size() && AwRemote(g_aw.botList[(size_t)who])) Notify("~r~" + g_aw.botList[(size_t)who].name + "~s~ has the bomb. Keep away!");
    }
    for (auto &b : g_aw.botList) b.retaskAt = 0;   // the bots change their plan at once
}
// Hot Bomb between players: the host hands each round's bomb to someone; whoever holds it passes it by touching another
// player's car (its own game says so); at zero it goes off under its holder, and everybody else has survived the round
static void AwBombBoom(int who) {
    if (who == -1) Shard("~r~BOOM", "You were holding the bomb.");
    else {
        ++g_aw.score; Shard("~g~ROUND SURVIVED", std::to_string(g_aw.score) + " so far");
        if (who >= 0 && who < (int)g_aw.botList.size() && Exists(g_aw.botList[(size_t)who].veh)) {   // seen here too, without damage
            Vec3 p = Pos(g_aw.botList[(size_t)who].veh);
            N(N_ADD_EXPLOSION, p.x, p.y, p.z, 9, 1.f, 1, 0, 1.f, 1);
        }
    }
    g_aw.bombHolder = -2; g_aw.bombEnds = Now() + 4000;
}
static void AwHotBombOnline() {
    int now = Now(), n = (int)g_aw.botList.size();
    if (g_aw.bombHolder == -2) {   // between rounds
        if (g_aw.host && now >= g_aw.bombEnds) {
            std::vector<int> who{-1};
            for (int i = 0; i < n; ++i) if (!g_aw.botList[(size_t)i].out) who.push_back(i);
            int pick = who[(size_t)Rand((int)who.size())];
            AwGiveBomb(pick);
            g_aw.bombEnds = now + 25000;
            AwClaim('b', AwNameOf(pick), V3(0, 0, 0), 25000);
        }
        return;
    }
    int hv = AwHolderVeh();
    Vec3 hp{}; bool seen = false;
    if (Exists(hv)) { hp = Pos(hv); seen = true; }
    else if (g_aw.bombHolder >= 0 && g_aw.bombHolder < n && Exists(g_aw.botList[(size_t)g_aw.bombHolder].ped)) { hp = Pos(g_aw.botList[(size_t)g_aw.bombHolder].ped); seen = true; }
    if (seen) N(N_DRAW_MARKER, 0, hp.x, hp.y, hp.z + 2.6f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.2f, 1.2f, 1.2f, 255, 40, 20, 220, 1, 0, 2, 1, 0, 0, 0);
    if (g_aw.bombHolder == -1) {
        if (now - g_aw.lastPass > 1500 && Exists(g_aw.myVeh))
            for (int i = 0; i < n; ++i) {
                AwBot &b = g_aw.botList[(size_t)i];
                if (b.out || !Exists(b.veh)) continue;
                if (NB(N<int>(N_IS_ENTITY_TOUCHING_ENTITY, g_aw.myVeh, b.veh)) || Dist(Pos(g_aw.myVeh), Pos(b.veh)) < 3.2f) {
                    AwGiveBomb(i);
                    AwClaim('b', b.name, V3(0, 0, 0), std::max(0, g_aw.bombEnds - now));
                    break;
                }
            }
        if (g_aw.bombHolder == -1 && now >= g_aw.bombEnds) {
            if (Exists(g_aw.myVeh)) N(N_EXPLODE_VEHICLE, g_aw.myVeh, 1, 0);
            AwClaim('x', AwMyName(), V3(0, 0, 0), 0);
            AwBombBoom(-1);
        }
    } else if (g_aw.host && now >= g_aw.bombEnds + 3000) {   // its holder never said it went off (it left): the host does
        int who = g_aw.bombHolder;
        AwClaim('x', AwNameOf(who), V3(0, 0, 0), 0);
        AwBombBoom(who);
    }
}
// a claim that stands: the bomb, the flag, the ball's owner
static void AwObject(char what, const std::string &name, const Vec3 &p, int ms) {
    int who = AwWho(name);
    if (what == 'b') { if (who != -2) { AwGiveBomb(who); g_aw.bombEnds = Now() + ms; } }
    else if (what == 'x') AwBombBoom(who);
    else if (what == 'g') { g_aw.flag = p; g_aw.flagCarrier = -2; g_aw.flagAt = 0; }
    else if (what == 't') { if (who != -2) AwFlagTake(who); }
    else if (what == 'c') { if (who != -2) AwFlagCaptured(who == -1 || (who >= 0 && g_aw.botList[(size_t)who].team == 1)); }
    else if (what == 'k') g_aw.ballOwner = name;
}
// the other players' messages (Buzzer.inc hands over every "aw..." kind)
static void AwMessage(unsigned from, const std::string &kind, const std::string &text) {
    if (kind == "awv") {   // a player of my job only watches it (1), or plays after all (0: only before the event)
        std::vector<std::string> v = Split(text, '|');
        if (v.size() < 2 || v[0].empty() || !g_coop.id || v[0] == AwMyName()) return;
        bool on = v[1] == "1", had = AwViewer(v[0]), running = !g_aw.solo && (g_aw.phase == AWP_COUNTDOWN || g_aw.phase == AWP_PLAYING);
        if (on && !had) { AwViewerSet(v[0], true); Log("arena: %s only watches job %u", v[0].c_str(), g_coop.id); if (running) AwPeersTick(true); }
        else if (!on && had && !running) AwViewerSet(v[0], false);
        return;
    }
    if (g_aw.solo || (g_aw.phase != AWP_COUNTDOWN && g_aw.phase != AWP_PLAYING)) return;
    std::vector<std::string> a = Split(text, '|');
    if (kind == "aws" && a.size() >= 9) {   // a player's progress
        int w = AwPeerFrom(from, a[0]);
        if (w < 0) return;
        AwBot &b = g_aw.botList[(size_t)w];
        b.cp = std::atoi(a[1].c_str()); b.score = std::atoi(a[2].c_str()); b.lives = std::atoi(a[3].c_str());
        bool out = a[4] == "1"; int fin = std::atoi(a[5].c_str());
        b.kills = std::atoi(a[6].c_str()); b.inBox = a[7] == "1"; b.timeMs = std::atoi(a[8].c_str());
        if (out && !b.out) {
            b.out = true;
            if (g_aw.mode == AWM_BUZZER) Notify("~g~" + b.name + " ran out of time.~s~ " + std::to_string(AwAliveBots() + (g_aw.myOut ? 0 : 1)) + " left.");
            else if (g_aw.mode == AWM_TAGTEAM && b.team != 1) Notify("~g~" + b.name + " is out!");
        }
        if (fin && !b.finished) {
            b.finished = ++g_aw.finishedBots;
            if (g_aw.mode == AWM_WRECKIT) { Notify("~b~" + b.name + "~s~ finished (" + Ordinal(b.finished + (g_aw.myPlace ? 1 : 0)) + ")."); AwRaceEndCheck(); }
        }
        return;
    }
    if (kind == "awq") { if (g_aw.host && g_aw.layout) AwSendLayout(from, false); return; }
    if (kind == "awl") {   // the host's checkpoints
        if (g_aw.host || g_aw.layout || a.size() < 2) return;
        g_aw.cps.clear();
        for (auto &t : Split(a[1], ';')) { Vec3 p; if (AwPtOf(t, p)) g_aw.cps.push_back(p); }
        return;
    }
    if (kind == "awt") {   // the host's traps, from that place in the list on
        if (g_aw.host || g_aw.layout || a.size() < 2) return;
        int at = std::atoi(a[0].c_str());
        for (auto &t : Split(a[1], ';')) {
            std::vector<std::string> f = Split(t, ',');
            Vec3 p;
            if (f.size() < 4 || at < 0 || at > 40 || !AwPtOf(f[1] + "," + f[2] + "," + f[3], p)) continue;
            if ((int)g_aw.trapList.size() <= at) g_aw.trapList.resize((size_t)at + 1);
            AwTrap &tr = g_aw.trapList[(size_t)at];
            if (Exists(tr.obj)) DeleteEntity(tr.obj);
            tr = AwTrap(); tr.kind = std::max(0, std::min((int)AWT_COUNT - 1, std::atoi(f[0].c_str()))); tr.p = p; tr.h = (float)((at * 67) % 360);
            AwTrapMake(tr);
            ++at;
        }
        return;
    }
    if (kind == "awp") {   // the host's places: the layout is complete
        std::vector<std::string> p = Split(text, ';');
        if (g_aw.host || g_aw.layout || p.size() < 4) return;
        AwPtOf(p[0], g_aw.pit); AwPtOf(p[1], g_aw.tagZone); AwPtOf(p[2], g_aw.ptA); AwPtOf(p[3], g_aw.ptB);
        AwLayoutApply();
        return;
    }
    if (kind == "awb") {   // Buzzer Beater: the checkpoints that are out (the host's list), less any I have just taken
        if (g_aw.host) return;
        g_aw.bbCps.clear();
        for (auto &t : Split(text, ',')) {
            if (t.empty()) continue;
            int k = std::atoi(t.c_str());
            auto it = g_aw.bbTaken.find(k);
            if (it != g_aw.bbTaken.end() && Now() - it->second < 1500) continue;
            g_aw.bbCps.push_back(k);
        }
        return;
    }
    if (kind == "awk") {   // the ball, from its owner
        int w = AwPeerFrom(from, "");
        if (a.size() < 2 || g_aw.mode != AWM_BOMBBALL || !Exists(g_aw.ball) || g_aw.goalAt || g_aw.ballOwner == AwMyName() || (w >= 0 && g_aw.botList[(size_t)w].name != g_aw.ballOwner)) return;
        Vec3 p; std::vector<std::string> v = Split(a[1], ',');
        if (!AwPtOf(a[0], p) || v.size() < 3) return;
        if (Dist(Pos(g_aw.ball), p) > 1.f) N(N_SET_ENTITY_COORDS_NO_OFFSET, g_aw.ball, p.x, p.y, p.z, 0, 0, 0);
        N(N_SET_ENTITY_VELOCITY, g_aw.ball, std::atoi(v[0].c_str()) / 10.f, std::atoi(v[1].c_str()) / 10.f, std::atoi(v[2].c_str()) / 10.f);
        return;
    }
    if (kind == "awo" && a.size() >= 6) {   // a claim: an older one, or the same number from a name that sorts later, loses
        int seq = std::atoi(a[0].c_str()); char what = a[1].empty() ? 0 : a[1][0]; int g = what == 'k' ? 1 : 0;
        if (seq < g_aw.objSeq[g] || (seq == g_aw.objSeq[g] && !(a[5] < g_aw.objBy[g]))) return;
        g_aw.objSeq[g] = seq; g_aw.objBy[g] = a[5];
        if (g == 0) g_aw.objText = text;
        Vec3 p{}; AwPtOf(a[3], p);
        AwObject(what, a[2], p, std::atoi(a[4].c_str()));
        return;
    }
    if (kind != "awe" || a.empty()) return;
    const std::string &e = a[0];
    if (e == "w" && a.size() >= 3) {   // a wreck: its victim says who did it
        if (a[1] != AwMyName()) return;
        ++g_aw.kills; Sound("Kill_List_Score", "DLC_AW_Frontend_Sounds");
        if (g_aw.mode == AWM_BUZZER && !g_aw.myOut) { g_aw.myTime += 15000; Notify("~g~+15 s~s~  " + a[2] + " wrecked"); }
        else Notify("~r~" + a[2] + " wrecked~s~  +10 AP");
    } else if (e == "m" && a.size() >= 2) {   // a mine went off under someone
        int i = AwTrapAt(std::atoi(a[1].c_str()), a.size() >= 3 ? a[2] : std::string());
        if (i < 0 || !Exists(g_aw.trapList[(size_t)i].obj)) return;
        AwTrap &t = g_aw.trapList[(size_t)i];
        N(N_ADD_EXPLOSION, t.p.x, t.p.y, t.p.z + 0.3f, 4, 0.4f, 1, 0, 1.f, 1);   // seen and heard here, no damage
        DeleteEntity(t.obj); t.obj = 0; t.nextAt = t.once ? 0 : Now() + 20000;
    } else if (e == "T" && a.size() >= 2) {   // someone in the box set a trap off (the Trap Cam)
        AwTrapSetOff(AwTrapAt(std::atoi(a[1].c_str()), a.size() >= 4 ? a[3] : std::string()));
    } else if (e == "V" && a.size() >= 4) {   // another player's spin: on my podium's screen if I am in the box
        if (a[3] != AwMyName()) AwRemoteWheelStart(std::atoi(a[1].c_str()), a[2], a[3]);
    } else if (e == "M" && a.size() >= 2) {   // an RC Bandito left a mine
        Vec3 p; if (AwPtOf(a[1], p)) AwMineDrop(p);
    } else if (e == "E" && a.size() >= 2) {   // a drone's EMP pulse
        Vec3 p; if (AwPtOf(a[1], p)) AwEmpAt(p, a.size() >= 3 ? a[2] : std::string());
    } else if (e == "D" && a.size() >= 3) {   // where a player's drone is
        int w = AwPeerFrom(from, a[2]); Vec3 p;
        if (w >= 0 && AwPtOf(a[1], p)) { g_aw.botList[(size_t)w].gadPt = p; g_aw.botList[(size_t)w].gadAt = Now(); }
    } else if (e == "S" && a.size() >= 3) {   // a turret in the box hit my car
        if (a[1] != AwMyName() || !Exists(g_aw.myVeh)) return;
        int w = AwWho(a[2]);
        if (w >= 0 && g_aw.botList[(size_t)w].team == 1) return;
        AwHitCar(g_aw.myVeh);
        g_aw.hitBy = a[2]; g_aw.hitAt = Now();
    } else if (e == "bbt" && a.size() >= 2) {   // Buzzer Beater: someone took that checkpoint
        auto it = std::find(g_aw.bbCps.begin(), g_aw.bbCps.end(), std::atoi(a[1].c_str()));
        if (it != g_aw.bbCps.end()) g_aw.bbCps.erase(it);
    } else if (e == "tag" && a.size() >= 2) {   // Tag Team: my partner tags me in
        if (a[1] == AwMyName() && g_aw.inBox && !g_aw.myOut) AwTagIn();
    } else if (e == "down" && a.size() >= 3) {   // Tag Team: my partner was wrecked: the team's lives, and I am in
        if (g_aw.partner.empty() || a[2] != g_aw.partner) return;
        g_aw.myLives = std::atoi(a[1].c_str());
        if (g_aw.myLives <= 0) { if (!g_aw.myOut) { g_aw.myOut = true; g_aw.outAt = Now(); Shard("~r~YOUR TEAM IS OUT", ""); } }
        else if (g_aw.inBox) AwTagIn();
    } else if (e == "G" && a.size() >= 3) {   // Bomb Ball: the host's game saw a goal, or the round's end
        if (g_aw.mode == AWM_BOMBBALL && !g_aw.host) AwBallScored(std::atoi(a[1].c_str()) == g_aw.side, std::atoi(a[2].c_str()), Exists(g_aw.ball) ? Pos(g_aw.ball) : g_aw.goalMine);
    } else if (e == "r" && a.size() >= 3) {   // Bomb Ball: a new ball in the middle
        if (g_aw.mode != AWM_BOMBBALL || g_aw.host || !g_aw.layout) return;
        g_aw.goalAt = 0;
        AwBallReset();
        g_aw.roundEnds = Now() + std::atoi(a[1].c_str()); g_aw.ballOwner = a[2];
    }
}
static void AwModeTick() {
    int me = Me();
    if (g_aw.mode == AWM_HOTBOMB && !g_aw.solo) { AwHotBombOnline(); return; }
    if (g_aw.mode == AWM_HOTBOMB) {
        auto alive = [](int v) { return Exists(v) && !Dead(v) && NB(N<int>(N_IS_VEHICLE_DRIVEABLE, v, 0)); };
        if (g_aw.bombHolder == -2 && Now() < g_aw.bombEnds) return;   // a breather between rounds
        if (g_aw.bombHolder == -2 || !alive(AwHolderVeh())) {   // a new round (or the holder got wrecked): the bomb goes to someone at random
            int n = (int)g_aw.botList.size(), pick = Rand(n + 1) - 1;
            if (pick >= 0 && !alive(g_aw.botList[pick].veh)) pick = -1;
            if (pick == -1 && !alive(g_aw.myVeh)) return;
            g_aw.bombEnds = Now() + 25000;
            AwGiveBomb(pick);
        }
        int hv = AwHolderVeh();
        if (Exists(hv)) {   // the marker over the holder
            Vec3 p = Pos(hv);
            N(N_DRAW_MARKER, 0, p.x, p.y, p.z + 2.6f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.2f, 1.2f, 1.2f, 255, 40, 20, 220, 1, 0, 2, 1, 0, 0, 0);
            if (Now() - g_aw.lastPass > 1500) {   // passing: touch another car
                if (g_aw.bombHolder != -1 && Exists(g_aw.myVeh) && NB(N<int>(N_IS_ENTITY_TOUCHING_ENTITY, hv, g_aw.myVeh))) AwGiveBomb(-1);
                else for (int i = 0; i < (int)g_aw.botList.size(); ++i)
                    if (i != g_aw.bombHolder && Exists(g_aw.botList[i].veh) && NB(N<int>(N_IS_ENTITY_TOUCHING_ENTITY, hv, g_aw.botList[i].veh))) { AwGiveBomb(i); break; }
            }
        }
        if (Now() >= g_aw.bombEnds) {   // boom: whoever holds it goes up, everybody else survived the round
            int h2 = AwHolderVeh();
            if (Exists(h2)) N(N_EXPLODE_VEHICLE, h2, 1, 0);
            if (g_aw.bombHolder == -1) Shard("~r~BOOM", "You were holding the bomb.");
            else { ++g_aw.score; Shard("~g~ROUND SURVIVED", std::to_string(g_aw.score) + " so far"); }
            g_aw.bombHolder = -2; g_aw.bombEnds = Now() + 4000;
        }
        return;
    }
    if (g_aw.mode == AWM_GAMESMASTERS && !g_aw.cps.empty()) {
        Vec3 c = g_aw.cps[(size_t)g_aw.score % g_aw.cps.size()], nx = g_aw.cps[(size_t)(g_aw.score + 1) % g_aw.cps.size()];
        if (!g_aw.cpHandle) {
            g_aw.cpHandle = N<int>(N_CREATE_CHECKPOINT, 1, c.x, c.y, c.z - 1.f, nx.x, nx.y, nx.z, 10.f, 255, 140, 0, 170, 0);
            N(N_SET_CHECKPOINT_CYLINDER_HEIGHT, g_aw.cpHandle, 8.f, 8.f, 10.f);
            g_aw.cpBlip = CoordBlip(c, 1, 47, "Checkpoint", false);
        }
        Vec3 mp = Pos(me);
        if (std::hypot(mp.x - c.x, mp.y - c.y) < 10.f && std::fabs(mp.z - c.z) < 8.f) {
            ++g_aw.score;
            AwCpClear();
            Sound("CHECKPOINT_NORMAL", "HUD_MINI_GAME_SOUNDSET");
        }
    }
}

// ---- HUD, results, each frame
static void AwHud() {
    int row = 0;
    RaceBar(row++, "TIME LEFT", RaceTime(std::max(0, g_aw.endAt - Now())).substr(0, 5));
    if (g_aw.viewer) {   // only watching: who is still in, nothing of mine
        RaceBar(row++, "CONTENDERS", std::to_string(AwAliveBots()), true);
        return;
    }
    if (g_aw.mode == AWM_HOTBOMB) {
        RaceBar(row++, "BOMB", AwLabel(g_aw.bombHolder));
        RaceBar(row++, "FUSE", RaceTime(std::max(0, g_aw.bombEnds - Now())).substr(0, 5));
        RaceBar(row++, "ROUNDS", std::to_string(g_aw.score), true);
        return;
    }
    if (g_aw.mode == AWM_FLAGWAR) {
        RaceBar(row++, "FLAG", g_aw.flagCarrier >= -1 ? AwLabel(g_aw.flagCarrier) : "FREE");
        RaceBar(row++, g_aw.solo ? "BOTS" : "THEM", std::to_string(g_aw.botScore));
        RaceBar(row++, g_aw.solo ? "YOU" : "YOUR TEAM", std::to_string(g_aw.score), true);
        return;
    }
    if (g_aw.mode == AWM_WRECKIT) {
        int n = std::max<int>(1, (int)g_aw.cps.size());
        RaceBar(row++, "LAP", std::to_string(std::min(g_aw.laps, g_aw.score / n + 1)) + "/" + std::to_string(g_aw.laps));
        RaceBar(row++, "POSITION", std::to_string(AwRacePlace()) + "/" + std::to_string(1 + (int)g_aw.botList.size()), true);
        return;
    }
    if (g_aw.mode == AWM_TAGTEAM) {
        RaceBar(row++, "TEAMS LEFT", std::to_string((g_aw.myOut ? 0 : 1) + AwTeamsAlive()));
        RaceBar(row++, "IN THE ARENA", g_aw.inBox ? "PARTNER" : "YOU");
        RaceBar(row++, "LIVES", std::to_string(g_aw.myLives), true);
        return;
    }
    if (g_aw.mode == AWM_BOMBBALL) {
        RaceBar(row++, "ROUND", RaceTime(std::max(0, g_aw.roundEnds - Now())).substr(0, 5));
        RaceBar(row++, g_aw.solo ? "BOTS" : "THEM", std::to_string(g_aw.botScore));
        RaceBar(row++, g_aw.solo ? "YOU" : "YOUR TEAM", std::to_string(g_aw.score), true);
        return;
    }
    if (g_aw.mode == AWM_BUZZER) {
        RaceBar(row++, "PLAYERS LEFT", std::to_string(AwAliveBots() + (g_aw.myOut ? 0 : 1)));
        RaceBar(row++, "YOUR TIME", RaceTime(std::max(0, g_aw.myTime)).substr(0, 5), true);
        return;
    }
    if (g_aw.mode == AWM_MONSTERS && !g_aw.solo && g_aw.side == 1) { RaceBar(row++, "SMALL CARS WRECKED", std::to_string(g_aw.kills), true); return; }   // online, in a monster truck
    RaceBar(row++, g_aw.mode == AWM_MONSTERS ? "WRECKED" : "DEATHS", std::to_string(g_aw.deaths));
    if (g_aw.mode == AWM_GAMESMASTERS) RaceBar(row++, "CHECKPOINTS", std::to_string(g_aw.score), true);
    else if (g_aw.mode == AWM_CARNAGE) RaceBar(row++, "KILLS", std::to_string(g_aw.kills), true);
}
static void AwResults() {
    if (!g_aw.solo) {   // between players: the server's standings, and what each position was paid
        std::vector<DmScore> sc = DmScores();
        if (!sc.empty()) g_awScores = sc;
        static const double share[8] = {1.0, 0.75, 0.6, 0.5, 0.4, 0.35, 0.3, 0.25};
        bool scored = g_aw.mode != AWM_CARNAGE;
        const char *c1 = g_aw.mode == AWM_WRECKIT || g_aw.mode == AWM_GAMESMASTERS ? "CHECKPOINTS" : g_aw.mode == AWM_BUZZER ? "SECONDS" : g_aw.mode == AWM_HOTBOMB ? "ROUNDS" :
                         g_aw.mode == AWM_FLAGWAR ? "TEAM FLAGS" : g_aw.mode == AWM_BOMBBALL ? "TEAM POINTS" : g_aw.mode == AWM_CARNAGE ? "KILLS" : "POINTS";
        std::vector<JobBoardRow> rows;
        for (size_t i = 0; i < g_awScores.size(); ++i) {
            const DmScore &x = g_awScores[i];
            JobBoardRow row; row.me = x.me;
            int w = x.me ? -1 : AwWho(x.name);
            std::string third = scored ? (x.deaths ? RaceTime(x.deaths) : std::string("-")) : std::to_string(x.deaths);   // a scored event: the finish time (Wreck It)
            row.cells = {Ordinal((int)i + 1) + "   " + (x.me ? (AwMyName().empty() ? std::string("You") : AwMyName()) : x.name), std::to_string(x.kills), third,
                         std::to_string(x.me ? g_aw.kills : w >= 0 ? g_aw.botList[(size_t)w].kills : 0), g_aw.noPay ? std::string("-") : Money((long long)(g_aw.payout * share[i < 8 ? i : 7]))};
            rows.push_back(row);
        }
        JobBoard(std::string(AW_MODES[g_aw.mode].name) + ": " + AW_THEMES[g_aw.theme].name, std::to_string(g_aw.minutes) + " minutes", JB_VERSUS,
                 {{"POSITION", 0.f}, {c1, 0.5f}, {scored ? "TIME" : "DEATHS", 0.66f}, {"WRECKS", 0.79f}, {"CASH", 0.91f}}, rows, 4);
        return;
    }
    bool fw = g_aw.mode == AWM_FLAGWAR || g_aw.mode == AWM_BOMBBALL, placed = g_aw.mode == AWM_WRECKIT || g_aw.mode == AWM_BUZZER;
    const char *c1 = g_aw.mode == AWM_HOTBOMB ? "ROUNDS SURVIVED" : g_aw.mode == AWM_GAMESMASTERS ? "CHECKPOINTS" : g_aw.mode == AWM_FLAGWAR ? "YOUR FLAGS" : fw ? "YOUR POINTS" : placed ? "POSITION" : "KILLS";
    const char *c2 = g_aw.mode == AWM_MONSTERS ? "TIMES WRECKED" : g_aw.mode == AWM_FLAGWAR ? "BOTS' FLAGS" : fw ? "BOTS' POINTS" : g_aw.mode == AWM_TAGTEAM ? "LIVES LEFT" : "DEATHS";
    int v1 = g_aw.mode == AWM_HOTBOMB || g_aw.mode == AWM_GAMESMASTERS || fw ? g_aw.score : placed ? g_aw.myPlace : g_aw.kills, v2 = fw ? g_aw.botScore : g_aw.mode == AWM_TAGTEAM ? g_aw.myLives : g_aw.deaths;
    JobBoardRow me; me.me = true;
    me.cells = {g_myName.empty() ? std::string("You") : g_myName, std::to_string(v1), std::to_string(v2), std::to_string((int)g_aw.botList.size()), std::to_string(AwApGet())};
    JobBoard(std::string(AW_MODES[g_aw.mode].name) + ": " + AW_THEMES[g_aw.theme].name, "", JB_VERSUS,
             {{"PLAYER", 0.f}, {c1, 0.48f}, {c2, 0.65f}, {"BOTS", 0.79f}, {"AP TOTAL", 0.9f}}, {me});
}
static void ArenaWarTick() {
    AwWatchTick();
    AwFollowJob();
    if (g_aw.phase == AWP_NONE || g_aw.phase == AWP_LOBBY) return;
    int me = Me();
    AwForceRoom();
    if (!g_aw.solo && (g_aw.phase == AWP_COUNTDOWN || g_aw.phase == AWP_PLAYING)) AwPeersTick();
    // over for everyone as soon as its job is: passed by the host (whose game may have cut it short: the last one standing,
    // everyone finished), closed, or another job in its place. Until 2026-11-12 a member played on to its own clock's end
    // after the host had passed the job and everyone had been paid
    if (!g_aw.solo && (!g_coop.id || g_coop.id != g_aw.jobId || (g_coop.kind != 2 && g_coop.kind != 4) || g_coop.status >= COOP_PASSED) && g_aw.phase != AWP_RESULTS) {
        if (g_aw.phase == AWP_PLAYING) { g_aw.noPay = !(g_coop.id == g_aw.jobId && g_coop.status == COOP_PASSED); AwFinish(); }
        else { Notify("The Arena War event was cancelled."); AwCleanup(); return; }
    }
    if (g_aw.phase == AWP_COUNTDOWN) {
        int left = g_aw.startAt - Now();
        int n = left > 3000 ? -1 : left > 0 ? left / 1000 + 1 : 0;
        if (n != g_aw.lastCount && n >= 0 && NB(N<int>(N_HAS_SCALEFORM_MOVIE_LOADED, g_aw.countdownMovie))) {
            g_aw.lastCount = n;
            N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, g_aw.countdownMovie, "SET_MESSAGE");
            N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_TEXTURE_NAME_STRING, n ? std::to_string(n).c_str() : "GO");
            N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, 255); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, n ? 140 : 90); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, 0);
            N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_BOOL, 1);
            N(N_END_SCALEFORM_MOVIE_METHOD);
            Sound(n ? "3_2_1" : "GO", "HUD_MINI_GAME_SOUNDSET");
        }
        if (g_aw.lastCount >= 0) N(N_DRAW_SCALEFORM_MOVIE_FULLSCREEN, g_aw.countdownMovie, 255, 255, 255, 255, 0);
        AwHud();
        if (left <= 0 && !g_aw.solo && !g_aw.host && !g_aw.layout) {   // a member: the host's layout first (its own after 12 s without one)
            if (Now() - g_aw.layoutFrom > 12000) { Log("arena: no layout from the host: our own"); AwMakeLayout(); g_aw.layout = true; }
            else {
                if (Now() >= g_aw.layoutAskAt) { g_aw.layoutAskAt = Now() + 2000; AwSend("awq", AwMyName()); }
                Spinner("Waiting for the host's arena");
                return;
            }
        }
        if (left <= 0) {
            if (Exists(g_aw.myVeh)) N(N_FREEZE_ENTITY_POSITION, g_aw.myVeh, 0);
            for (auto &b : g_aw.botList) if (Exists(b.veh)) N(N_FREEZE_ENTITY_POSITION, b.veh, 0);
            g_aw.phase = AWP_PLAYING;
        }
        return;
    }
    if (g_aw.phase == AWP_PLAYING) {
        if (Now() - g_aw.startAt < 1500) N(N_DRAW_SCALEFORM_MOVIE_FULLSCREEN, g_aw.countdownMovie, 255, 255, 255, 255, 0);
        N(N_DISABLE_CONTROL_ACTION, 0, 75, 1);   // stay in the car
        // wrecked or killed: back in a fresh car (LocalOnline respawns YOU at a hospital if you die)
        bool boxed = g_aw.inBox || g_aw.myOut;   // Tag Team's box, out of the event: no car of yours meanwhile
        // killed (the bomb, a mine, a wreck with you inside): LocalOnline brings YOU back where you last were in the arena
        // (API v11), not at a hospital in the city with us fetching you from there a few seconds later (2026-11-12)
        if (LO().setRespawnPoint && !Dead(me) && !boxed) {
            static int respawnAt = 0;
            Vec3 rp = Pos(me);
            if (Now() >= respawnAt && std::hypot(rp.x - AW_CENTRE.x, rp.y - AW_CENTRE.y) < 150.f) {
                respawnAt = Now() + 2000;
                LO().setRespawnPoint(rp.x, rp.y, rp.z + 0.5f, N<float>(N_GET_ENTITY_HEADING, me), 8000);
            }
        }
        bool down = !boxed && (Dead(me) || !Exists(g_aw.myVeh) || Dead(g_aw.myVeh) || !NB(N<int>(N_IS_VEHICLE_DRIVEABLE, g_aw.myVeh, 0)));
        if (down && !g_aw.wasDown) {
            g_aw.wasDown = true; g_aw.downAt = Now(); ++g_aw.deaths;
            if (!g_aw.solo) {   // between players: whoever did it is told (its wreck)
                std::string by = AwWreckedBy();
                if (!by.empty()) { AwSend("awe", "w|" + by + "|" + AwMyName()); Notify("~r~" + by + "~s~ wrecked you."); }
            }
            if (g_aw.mode == AWM_BUZZER) { g_aw.myTime -= 10000; Notify("~r~Wrecked:~s~ -10 s."); }
            else if (g_aw.mode == AWM_TAGTEAM) {
                --g_aw.myLives;
                if (!g_aw.solo) AwSend("awe", "down|" + std::to_string(g_aw.myLives) + "|" + AwMyName());   // my partner comes in (or is out with me)
                if (g_aw.myLives <= 0) { g_aw.myOut = true; g_aw.outAt = Now(); Shard("~r~YOUR TEAM IS OUT", ""); if (g_aw.solo) g_aw.endAt = std::min(g_aw.endAt, Now() + 3000); }
                else if (g_aw.solo || !g_aw.partner.empty()) { g_aw.wasDown = false; if (!Dead(me)) AwTagOut(true); else g_aw.wasDown = true; }
                else Notify("~r~Wrecked.~s~ " + std::to_string(g_aw.myLives) + (g_aw.myLives == 1 ? " life left." : " lives left."));
            } else Notify("~r~Wrecked.~s~ Back in the arena in a moment.");
        }
        if (g_aw.wasDown && g_aw.mode == AWM_TAGTEAM && (g_aw.solo || !g_aw.partner.empty()) && !g_aw.myOut && !Dead(me) && Now() - g_aw.downAt > 2500) { g_aw.wasDown = false; AwTagOut(true); }
        if (!g_aw.solo && g_aw.myOut && !g_aw.inBox && !Dead(me) && Now() - g_aw.outAt > 2500) AwBoxEnter();   // out of the event: up to the box, watching
        if (g_aw.wasDown && !g_aw.myOut && !Dead(me) && Now() - g_aw.downAt > 2500) {
            g_aw.wasDown = false;
            N(N_DO_SCREEN_FADE_OUT, 300); Wait(350);
            N(N_SET_ENTITY_COORDS, me, AW_CENTRE.x, AW_CENTRE.y, g_aw.floorZ + 6.f, 0, 0, 0, 0);
            for (int i = 0; i < 10; ++i) { AwForceRoom(); Wait(30); }
            AwPlacePlayer();
            N(N_DO_SCREEN_FADE_IN, 400);
        }
        // alive but out of the arena (LocalOnline's hospital respawn can land after our return): back in, every 3 s at most
        if (!boxed && !g_aw.wasDown && !Dead(me) && std::hypot(Pos(me).x - AW_CENTRE.x, Pos(me).y - AW_CENTRE.y) > 150.f && Now() - g_aw.downAt > 3000) {
            g_aw.downAt = Now();
            Log("arena: you were outside the arena, bringing you back");
            N(N_DO_SCREEN_FADE_OUT, 300); Wait(350);
            N(N_SET_ENTITY_COORDS, me, AW_CENTRE.x, AW_CENTRE.y, g_aw.floorZ + 6.f, 0, 0, 0, 0);
            for (int i = 0; i < 10; ++i) { AwForceRoom(); Wait(30); }
            AwPlacePlayer();
            N(N_DO_SCREEN_FADE_IN, 400);
        }
        // on its roof or stuck: a fresh car after 3 s, like Online's arena (not a death)
        if (!down && Exists(g_aw.myVeh)) {
            bool stuck = NB(N<int>(N_IS_VEHICLE_STUCK_ON_ROOF, g_aw.myVeh)) || NB(N<int>(N_IS_VEHICLE_STUCK_TIMER_UP, g_aw.myVeh, 1, 4000)) ||
                         NB(N<int>(N_IS_VEHICLE_STUCK_TIMER_UP, g_aw.myVeh, 3, 4000));
            if (Pos(g_aw.myVeh).z < g_aw.floorZ - 6.f && Pos(g_aw.myVeh).z < 99.f) {   // fell through the floor: a new car now
                g_aw.stuckSince = 0;
                N(N_DO_SCREEN_FADE_OUT, 250); Wait(300);
                AwPlacePlayer();
                N(N_DO_SCREEN_FADE_IN, 300);
                stuck = false;
            }
            if (stuck) {
                if (!g_aw.stuckSince) g_aw.stuckSince = Now();
                Text("Stuck: a new car in " + std::to_string(std::max(0, 3 - (Now() - g_aw.stuckSince) / 1000)), 0.5f, 0.85f, 0.45f, 4, 255, 200, 80, 255, 0, 1.f, true);
                if (Now() - g_aw.stuckSince > 3000) {
                    g_aw.stuckSince = 0;
                    N(N_DO_SCREEN_FADE_OUT, 250); Wait(300);
                    AwPlacePlayer();
                    N(N_DO_SCREEN_FADE_IN, 300);
                }
            } else g_aw.stuckSince = 0;
        }
        if (g_aw.solo) AwBotsTick();
        AwTrapsTick();
        if (g_aw.inBox) { if (g_aw.gadget != AWG_RC) AwBoxHold(); AwWheelTick(); AwRemoteWheelTick(); AwGadgetTick(); AwTrapCamTick(); }
        else if (g_awRw.until) AwRemoteWheelEnd();
        AwEmpTick();
        if (g_aw.mode == AWM_FLAGWAR) AwFlagTick();
        if (g_aw.mode == AWM_WRECKIT) AwWreckItTick();
        if (g_aw.mode == AWM_TAGTEAM) AwTagTeamTick();
        if (g_aw.mode == AWM_BOMBBALL) AwBombBallTick();
        if (g_aw.mode == AWM_BUZZER) AwBuzzerTick();
        AwModeTick();
        if (!g_aw.solo) AwStateTick();
        AwHud();
        if (Now() >= g_aw.endAt) {
            if (!g_aw.solo && g_aw.host && LO().jobUpdate && !g_aw.ended) { g_aw.ended = true; g_aw.passAt = Now() + 1500; }   // passed a moment later: everyone's last score first
            AwFinish();
        }
        return;
    }
    if (g_aw.phase == AWP_RESULTS) {
        if (g_aw.passAt && Now() >= g_aw.passAt) { g_aw.passAt = 0; if (LO().jobUpdate) LO().jobUpdate(COOP_PASSED, 0, -376.f, -1862.f, 20.f, ""); }
        if (!JobCelebrating() && !NjActive()) AwResults();
        if (Now() > g_aw.resultsUntil && !g_aw.voting) { g_aw.voting = true; NextJobArena(g_aw.mode, !g_aw.solo, g_aw.solo || g_aw.host); }   // then Online's vote on the next job
    }
}

// ---- the Arena War menu (Interaction Menu, or E at the Maze Bank Arena)
static bool ArenaWarMenu(const Frame &f, std::string &title, std::string &sub, std::vector<Item> &items) {
    if ((int)f.id != AW_MENU) return false;
    title = "Arena War"; sub = "EVENTS";
    if (g_aw.host && g_aw.phase == AWP_LOBBY) {
        int n = g_coop.members.empty() ? 1 : 2;
        for (char c : g_coop.members) if (c == ',') ++n;
        items.push_back({"Start Arena War", std::to_string(n) + (n == 1 ? " player" : " players"), "Everyone in the lobby goes into the arena.", [] { CloseMenu(); AwHostStart(); }});
        items.push_back({"Cancel", "", "", [] { if (LO().jobUpdate) LO().jobUpdate(COOP_CLOSED, 0, 0, 0, 0, ""); g_aw = AwRun(); CloseMenu(); }});
        return true;
    }
    if (g_aw.phase != AWP_NONE) { items.push_back({"Leave the Arena", "", "", [] { CloseMenu(); if (!g_aw.solo && !g_aw.host && LO().jobJoin) LO().jobJoin(0);
        if (g_aw.phase != AWP_RESULTS) Notify("You left the event: no rewards.");   // like Online: quitters get nothing
        AwCleanup(); }}); return true; }
    int th = g_awSel[0], mode = g_awSel[6] % AWM_COUNT;
    g_awSel[1] = AwFixMap(th, g_awSel[1]);
    int playable = 0, pos = 0;
    for (int m = 0; m < AW_THEMES[th].maps; ++m) if (!AwMapBare(th, m)) { ++playable; if (m == g_awSel[1]) pos = playable; }
    items.push_back({"Mode", std::string("< ") + AW_MODES[mode].name + " >", AW_MODES[mode].desc, [] { g_awSel[6] = (g_awSel[6] + 1) % AWM_COUNT; }});
    items.push_back({"Theme", std::string("< ") + AW_THEMES[th].name + " >", std::string("Arena vehicles in their ") + AW_THEMES[th].variant + " versions.",
                     [] { g_awSel[0] = (g_awSel[0] + 1) % 3; g_awSel[1] = 0; }});
    items.push_back({"Map", "< " + std::to_string(pos) + " / " + std::to_string(playable) + " >", "The arena's layout.", [] { g_awSel[1] = AwFixMap(g_awSel[0], g_awSel[1] + 1); }});
    items.push_back({"Lighting", std::string("< ") + AW_LIGHTS[g_awSel[2]].name + " >", "", [] { g_awSel[2] = (g_awSel[2] + 1) % NAW_LIGHTS; }});
    std::string vname = std::string(AW_VEHS[g_awSel[3]][0]) + " (" + AW_THEMES[th].variant + ")";
    items.push_back({"Vehicle", "< " + vname + " >", "If you own this model, its upgrades come with it.", [] { g_awSel[3] = (g_awSel[3] + 1) % NAW_VEHS; }});
    items.push_back({"Bots (solo)", "< " + std::to_string(g_awSel[4] * 2) + " >", "AI drivers that come for you.", [] { g_awSel[4] = (g_awSel[4] + 1) % 5; }});
    items.push_back({"Time", "< " + std::to_string(AW_MINUTES[g_awSel[5]]) + " min >", "", [] { g_awSel[5] = (g_awSel[5] + 1) % 3; }});
    items.push_back({"Traps", g_awSel[7] ? "< On >" : "< Off >", "Flippers, fire pits, mines and spikes on the arena floor.", [] { g_awSel[7] = !g_awSel[7]; }});
    if (AwCanWatch()) items.push_back({"Join events as", g_awWatch ? "< Spectator >" : "< Contender >",
                     "Another player's event: play it, or only watch it from the spectator box with its Trap Cam, wheel and gadgets. Spectators earn nothing.", [] { g_awWatch = !g_awWatch; }});
    items.push_back({"Play", "", "The event's lobby: mode, arena, vehicle and the rest, alone or online.", [] { CloseMenu(); OpenAwCorona(); }});
    items.push_back({"Arena Career", "Level " + std::to_string(AwLevel(AwApGet())), "Arena Points are earned in every Arena War event. " + AwCareerLine(), nullptr});
    items.push_back({"Set GPS to the Maze Bank Arena", "", "", [] { N(N_SET_NEW_WAYPOINT, -376.f, -1862.f); CloseMenu(); }});
    return true;
}
// at the Maze Bank Arena: the Arena War blip and E to open the menu
static int g_awBlip = 0;
static void ArenaWarWorldTick() {
    if (!YouActive()) { RemoveBlip(g_awBlip); return; }
    if (!g_awBlip) {
        g_awBlip = CoordBlip(V3(-376.f, -1862.f, 20.f), 643, 0, "Arena War", true);
    }
    if (g_menuOpen || g_aw.phase != AWP_NONE || g_mActive || InAnyVehicle()) return;
    if (Dist(Pos(Me()), V3(-376.f, -1862.f, 20.f)) < 3.f) {
        Help("Press ~INPUT_CONTEXT~ for Arena War.");
        if (JustPressed(51)) { g_menuOpen = true; g_stack.clear(); Open((MenuId)AW_MENU); }
    }
}
