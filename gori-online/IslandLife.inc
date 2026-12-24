// ---------------------------------------------------------------- Isla Neón life
// Traffic, people and flights, by zone. The roads have real vehicle nodes (IslandBuilder IslaLife.cs, nodesNNN.ynd), so the
// drivers use the game's own driving AI (lanes, junctions, braking, fleeing) and the GPS works; what drives depends on the
// zone: supercars on Ocean Drive and the boulevard, Cayo-style off-roaders round the volcano, classics on the coast road...
// The island has no navmesh: people follow ISL_WALK (pavements, zebra crossings, promenade, beaches, pier, decks) and use the
// furniture in ISL_SEATS. Cars and people are ours (GTA would delete them out of sight) but LocalOnline is told to show them
// to the other players like ambient ones (IslShare).
// Included from GoriOnline.cpp. Data: island_life.h.
#define ISL_CNT(a) ((int)(sizeof a / sizeof *a))
struct IslCar { int veh = 0, ped = 0, mate = 0, zone = 0, dest = -1, lastMove = 0, lastTask = 0; float speed = 12.f; Vec3 lastPos{}; };
enum { IP_WALK, IP_JOG, IP_SEAT, IP_FOLLOW };
struct IslPed { int ped = 0, kind = IP_WALK, node = -1, prev = -1, seat = -1, until = 0, fear = 0, lastMove = 0, pal = 0; Vec3 lastPos{}; };
static std::vector<IslCar> g_islCars;
static std::vector<IslPed> g_islPeds;
static int g_islFl_veh();
static std::vector<int> g_partyPeds;
static std::set<int> g_islCross;             // walk ways (node * 8 + neighbour) that cross a road
static int g_islParked[2] = {0, 0}, g_islLast = 0, g_partyEnds = 0, g_islScare = 0;
static Vec3 g_islScareAt{};
static bool g_islNodes = false;              // the road nodes are really there (an older map pack has none)

#define ISL_L(name, ...) static const char *name[] = {__VA_ARGS__, nullptr}
ISL_L(ICL_LUX, "t20", "zentorno", "osiris", "turismor", "entityxf", "adder", "cheetah", "infernus", "tempesta", "nero", "reaper", "krieger", "thrax", "emerus", "furia", "zorrusso", "italigtb", "tyrant", "windsor2", "superd", "cogcabrio", "comet3", "carbonizzare", "banshee", "surano", "ninef2", "rapidgt2", "feltzer2", "jester", "massacro", "hakuchou");
ISL_L(ICL_CITY, "schafter3", "felon2", "oracle2", "tailgater", "sentinel", "zion2", "jackal", "f620", "exemplar", "baller3", "cavalcade2", "dubsta2", "huntley", "surge", "comet2", "taxi", "taxi", "vader", "faggio2", "coquette", "elegy2", "bati");
ISL_L(ICL_AIR, "taxi", "taxi", "stretch", "schafter3", "baller4", "cognoscenti", "superd", "rentalbus", "oracle2");
ISL_L(ICL_VILLAGE, "issi2", "peyote", "tornado", "manana", "blista", "surfer", "minivan", "seminole", "faggio2", "emperor", "regina", "panto", "ingot", "bmx");
ISL_L(ICL_VOLCANO, "winky", "verus", "squaddie", "vetir", "manchez2", "kamacho", "bodhi2", "dloader", "sandking", "mesa3", "blazer", "bifta", "brawler", "rebel2", "dubsta3", "caracara2", "everon", "hellion", "yosemite3");
ISL_L(ICL_BEACH, "bifta", "kalahari", "surfer", "surfer2", "dune", "rebel2", "manana", "issi2", "peyote", "blazer", "winky", "tornado2");
ISL_L(ICL_HARBOUR, "bobcatxl", "bison", "youga2", "rumpo", "sadler", "burrito3", "mule", "bison3");
ISL_L(ICL_MANSION, "windsor", "windsor2", "superd", "xls", "baller4", "toros", "rebla", "t20", "entityxf", "adder", "cognoscenti");
ISL_L(ICL_SCENIC, "comet2", "feltzer3", "coquette3", "jb700", "ztype", "btype", "monroe", "casco", "stinger", "infernus2", "cheetah2", "torero", "turismo2", "stingergt", "akuma", "sanchez2");
static const char **ISL_ZCARS[IZ_N] = {ICL_LUX, ICL_CITY, ICL_AIR, ICL_VILLAGE, ICL_VOLCANO, ICL_BEACH, ICL_HARBOUR, ICL_MANSION, ICL_SCENIC, ICL_CITY};
ISL_L(IPL_LUX, "a_f_y_bevhills_01", "a_f_y_bevhills_02", "a_f_y_bevhills_03", "a_f_y_bevhills_04", "a_m_y_bevhills_01", "a_m_y_bevhills_02", "a_m_m_bevhills_01", "a_f_m_bevhills_02", "a_f_y_vinewood_01", "a_f_y_vinewood_04", "a_m_y_vinewood_01", "a_m_y_vinewood_03");
ISL_L(IPL_CITY, "a_f_y_business_01", "a_f_y_business_02", "a_f_y_business_04", "a_m_y_business_01", "a_m_y_business_02", "a_m_m_business_01", "a_f_y_hipster_02", "a_f_y_hipster_04", "a_m_y_hipster_01", "a_m_y_hipster_03", "a_f_y_genhot_01", "a_m_y_latino_01", "a_f_y_tourist_02");
ISL_L(IPL_AIR, "s_m_m_pilot_01", "s_f_y_airhostess_01", "s_m_y_airworker", "a_m_y_business_02", "a_f_y_business_02", "a_f_y_tourist_02", "a_m_m_tourist_01");
ISL_L(IPL_VILLAGE, "a_m_m_genfat_01", "a_f_o_genstreet_01", "a_m_o_genstreet_01", "a_m_y_genstreet_01", "a_m_y_genstreet_02", "a_f_y_eastsa_03", "a_m_m_farmer_01", "a_f_m_soucent_01", "a_m_y_skater_01", "a_m_m_socenlat_01");
ISL_L(IPL_HIKE, "a_f_y_hiker_01", "a_m_y_hiker_01", "a_f_y_tourist_01", "a_m_y_dhill_01", "a_m_m_tourist_01", "a_f_y_runner_01", "a_m_y_runner_01");
ISL_L(IPL_BEACH, "a_f_y_beach_01", "a_m_y_beach_01", "a_m_y_beach_02", "a_m_y_beach_03", "a_f_m_beach_01", "a_m_m_beach_01", "a_m_m_beach_02", "a_m_y_surfer_01", "a_m_y_musclbeac_01", "a_m_y_beachvesp_01", "a_m_y_beachvesp_02");
ISL_L(IPL_HARBOUR, "s_m_m_dockwork_01", "s_m_y_dockwork_01", "a_f_y_tourist_01", "a_m_y_beachvesp_01", "a_m_m_eastsa_01", "a_m_m_tourist_01");
ISL_L(IPL_MANSION, "s_m_m_highsec_01", "s_m_m_highsec_02", "a_f_y_bevhills_04", "a_m_m_bevhills_02", "s_m_m_gardener_01");
ISL_L(IPL_RESORT, "a_f_y_beach_01", "a_m_y_beach_01", "a_f_m_beach_01", "a_m_m_beach_01", "a_f_y_tourist_01", "a_f_y_tourist_02", "a_m_m_tourist_01", "a_m_y_beach_03");
static const char **ISL_ZPEDS[IZ_N] = {IPL_LUX, IPL_CITY, IPL_AIR, IPL_VILLAGE, IPL_HIKE, IPL_BEACH, IPL_HARBOUR, IPL_MANSION, IPL_HIKE, IPL_RESORT};
ISL_L(IPL_SPORT, "a_f_y_fitness_01", "a_f_y_fitness_02", "a_f_y_runner_01", "a_m_y_runner_01", "a_m_y_runner_02", "a_m_y_musclbeac_02");
ISL_L(IPL_DOGS, "a_c_husky", "a_c_retriever", "a_c_poodle", "a_c_westy", "a_c_shepherd");
static const float ISL_SPEED[IZ_N] = {11.f, 11.f, 13.f, 12.f, 13.f, 15.f, 11.f, 12.f, 18.f, 11.f};

static const char *IslPick(const char **l) { int n = 0; while (l[n]) ++n; return l[Rand(n)]; }
// Never holds the game up: asks for the model and answers true once it is in
static bool IslModel(uint32_t m) {
    if (!NB(N<int>(N_IS_MODEL_IN_CDIMAGE, m))) return false;
    if (NB(N<int>(N_HAS_MODEL_LOADED, m))) return true;
    N(N_REQUEST_MODEL, m);
    return false;
}
struct IslWant { uint32_t m = 0, m2 = 0; int since = 0, at = -1, kind = 0; };
static bool IslReady(IslWant &w) {     // 1: both models are in; gives up after 6 s
    bool a = IslModel(w.m), b = IslModel(w.m2);
    if (a && b) return true;
    if (Now() - w.since > 6000 || !NB(N<int>(N_IS_MODEL_IN_CDIMAGE, w.m)) || !NB(N<int>(N_IS_MODEL_IN_CDIMAGE, w.m2))) { N(N_SET_MODEL_AS_NO_LONGER_NEEDED, w.m); N(N_SET_MODEL_AS_NO_LONGER_NEEDED, w.m2); w = IslWant(); }
    return false;
}
static void IslShare(int e) { N(N_SET_ENTITY_AS_MISSION_ENTITY, e, 1, 1); if (LO().share) LO().share(e, true); }
static bool IslSeen(const Vec3 &p, float r, float maxd) { Vec3 mp = Pos(Me()); return Dist2(p, mp) < maxd && NB(N<int>(N_IS_SPHERE_VISIBLE, p.x, p.y, p.z + 1.f, r)); }
static void IslForget(int &e, bool ped) { if (Exists(e)) { int q = e; if (ped) N(N_SET_PED_AS_NO_LONGER_NEEDED, &q); else N(N_SET_VEHICLE_AS_NO_LONGER_NEEDED, &q); } e = 0; }
static void IslDrop(int &e, bool ped) {   // away with it, but never in front of somebody
    if (Exists(e) && (NB(N<int>(N_IS_ENTITY_ON_SCREEN, e)) && Dist2(Pos(e), Pos(Me())) < 150.f)) { IslForget(e, ped); return; }
    if (Exists(e)) N(N_SET_ENTITY_AS_MISSION_ENTITY, e, 1, 1);
    DeleteEntity(e);
}

// Another player's game brings its own cars and people: how many of them are round here (they count, so two players do not double the crowd)
static int IslOthers(const Vec3 &mp, bool peds) {
    static int next[2], count[2]; int now = Now(); if (now < next[peds]) return count[peds]; next[peds] = now + 3000;
    static int list[512]; int n = peds ? (shv_worldGetAllPeds ? shv_worldGetAllPeds(list, 512) : 0) : (shv_worldGetAllVehicles ? shv_worldGetAllVehicles(list, 512) : 0), c = 0;
    for (int i = 0; i < n; ++i) {
        int e = list[i]; if (e == Me() || Dist2(Pos(e), mp) > 230.f) continue;
        if (peds) { if (!NB(N<int>(N_IS_PED_HUMAN, e)) || NB(N<int>(N_IS_PED_IN_ANY_VEHICLE, e, 0)) || NB(N<int>(N_IS_PED_A_PLAYER, e))) continue; bool own = false; for (auto &p : g_islPeds) own |= p.ped == e || p.pal == e; c += !own; }
        else { int d = N<int>(N_GET_PED_IN_VEHICLE_SEAT, e, -1, 0); if (!Exists(d) || d == Me()) continue; bool own = e == g_islFl_veh(); for (auto &q : g_islCars) own |= q.veh == e; c += !own; }
    }
    return count[peds] = c;
}

// ------------------------------------------------ traffic
static Vec3 EdgeLane(const IslEdge &e, float t) {   // on the right-hand lane, t = 0..1 along the way
    float dx = e.x1 - e.x0, dy = e.y1 - e.y0, l = std::hypot(dx, dy) + 1e-3f, w = ISL_ROADINFO[e.road].width, o = e.oneway ? 0.f : e.lanes == 2 ? 2.7f + (Rand(2) ? 5.5f : 0.f) : w < 9.5f ? 2.f : 2.75f;
    return V3(e.x0 + dx * t + dy / l * o, e.y0 + dy * t - dx / l * o, e.z0 + (e.z1 - e.z0) * t);
}
static void IslDrive(IslCar &c, bool newDest) {
    if (newDest || c.dest < 0) {       // most trips stay in the car's own world: supercars between Ocean Drive, the boulevard and the mansion...
        for (int k = 0; k < 40; ++k) {
            c.dest = Rand(ISL_CNT(ISL_EDGES)); int z = ISL_EDGES[c.dest].zone;
            bool same = z == c.zone || (c.zone == IZ_LUX && (z == IZ_MANSION || z == IZ_CITY)) || (c.zone == IZ_VOLCANO && (z == IZ_BEACH || z == IZ_SCENIC)) || (c.zone == IZ_AIRPORT && (z == IZ_LUX || z == IZ_CITY)) || (c.zone == IZ_SCENIC && z == IZ_BEACH);
            if ((same || Rand(5) == 0) && Dist2(V3(ISL_EDGES[c.dest].x0, ISL_EDGES[c.dest].y0, 0), Pos(c.veh)) > 180.f) break;
        }
    }
    Vec3 t = EdgeLane(ISL_EDGES[c.dest], 0.5f);
    N(N_TASK_VEHICLE_DRIVE_TO_COORD_LONGRANGE, c.ped, c.veh, t.x, t.y, t.z, c.speed, 786603, 20.f);
    N(N_SET_PED_KEEP_TASK, c.ped, 1);
    c.lastTask = Now();
}
static bool IslAnyVehicle(const Vec3 &p, float r) { return NB(N<int>(N_IS_ANY_VEHICLE_NEAR_POINT, p.x, p.y, p.z, r)); }
static void SpawnIslandCar(const Vec3 &mp, IslWant &w) {
    if (w.at < 0) {
        float sp = MyVehicle() ? N<float>(N_GET_ENTITY_SPEED, MyVehicle()) : 0.f, lo = 90.f + sp * 2.f;
        for (int k = 0; k < 24 && w.at < 0; ++k) { int i = Rand(ISL_CNT(ISL_EDGES)); float d = Dist2(V3(ISL_EDGES[i].x0, ISL_EDGES[i].y0, 0), mp); if (d > lo && d < lo + 190.f) w.at = i; }
        if (w.at < 0) return;
        int z = ISL_EDGES[w.at].zone; w.kind = z; w.m = Joaat(IslPick(ISL_ZCARS[z])); w.m2 = Joaat(IslPick(ISL_ZPEDS[z == IZ_AIRPORT ? IZ_CITY : z])); w.since = Now();
    }
    if (!IslReady(w)) return;
    const IslEdge &e = ISL_EDGES[w.at]; Vec3 p = EdgeLane(e, 0.3f); IslWant k = w; w = IslWant();
    float d = Dist2(p, mp);
    if (d > 60.f && d < 330.f && !IslSeen(p, 4.f, 210.f) && !IslAnyVehicle(p, 13.f)) {
        float h = std::atan2(-(e.x1 - e.x0), e.y1 - e.y0) * 57.2958f;
        IslCar c; c.zone = k.kind; c.veh = N<int>(N_CREATE_VEHICLE, k.m, p.x, p.y, p.z + 0.5f, h, 0, 0, 0);
        if (c.veh) {
            c.ped = N<int>(N_CREATE_PED_INSIDE_VEHICLE, c.veh, 4, k.m2, -1, 0, 0);
            if (!c.ped) { DeleteEntity(c.veh); }
            else {
                N<int>(N_SET_VEHICLE_ON_GROUND_PROPERLY, c.veh, 5.0f);
                N(N_SET_VEHICLE_ENGINE_ON, c.veh, 1, 1, 0);
                N(N_SET_VEHICLE_DIRT_LEVEL, c.veh, k.kind == IZ_VOLCANO ? 6.f + Rand(8) : k.kind == IZ_LUX || k.kind == IZ_MANSION ? 0.f : (float)Rand(5));
                N(N_SET_DRIVER_ABILITY, c.ped, 1.f); N(N_SET_DRIVER_AGGRESSIVENESS, c.ped, 0.f);
                c.speed = ISL_SPEED[k.kind] * (0.9f + Rand(25) * 0.01f); N(N_SET_VEHICLE_FORWARD_SPEED, c.veh, c.speed * 0.7f);
                if (Rand(3) == 0 && N<int>(N_GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS, c.veh, 0, 0) > 0) { c.mate = N<int>(N_CREATE_PED_INSIDE_VEHICLE, c.veh, 4, k.m2, 0, 0, 0); if (c.mate) IslShare(c.mate); }
                c.lastPos = p; c.lastMove = Now(); IslDrive(c, true);
                IslShare(c.veh); IslShare(c.ped);
                g_islCars.push_back(c);
            }
        }
    }
    N(N_SET_MODEL_AS_NO_LONGER_NEEDED, k.m); N(N_SET_MODEL_AS_NO_LONGER_NEEDED, k.m2);
}
static void IslTrafficTick(const Vec3 &mp, int now) {
    for (size_t i = 0; i < g_islCars.size();) {
        IslCar &c = g_islCars[i];
        bool gone = !Exists(c.veh) || !Exists(c.ped) || Dead(c.veh) || Dead(c.ped) || N<int>(N_GET_PED_IN_VEHICLE_SEAT, c.veh, -1, 0) != c.ped;
        if (gone) { IslForget(c.mate, true); IslForget(c.ped, true); IslForget(c.veh, false); g_islCars.erase(g_islCars.begin() + i); continue; }      // the game takes care of what is left
        Vec3 vp = Pos(c.veh); float d = Dist2(vp, mp);
        if (Dist(vp, c.lastPos) > 2.f) { c.lastPos = vp; c.lastMove = now; }
        bool stuck = now - c.lastMove > 25000 || vp.z < -1.f;
        if (d > 430.f || (stuck && !IslSeen(vp, 4.f, 150.f))) { IslDrop(c.mate, true); IslDrop(c.ped, true); IslDrop(c.veh, false); g_islCars.erase(g_islCars.begin() + i); continue; }
        if (NB(N<int>(N_IS_PED_FLEEING, c.ped))) { c.lastTask = now; ++i; continue; }     // frightened: the game's own driving
        if (Dist2(vp, V3(ISL_EDGES[c.dest].x0, ISL_EDGES[c.dest].y0, 0)) < 30.f) IslDrive(c, true);
        else if (now - c.lastMove > 9000 && now - c.lastTask > 9000) IslDrive(c, true);
        else if (now - c.lastTask > 30000) IslDrive(c, false);
        ++i;
    }
    int hour = N<int>(N_GET_CLOCK_HOURS), want = hour >= 1 && hour < 6 ? 6 : 13;
    want = std::max(3, std::min(want, want + 5 - IslOthers(mp, false)));
    static IslWant w[2]; for (IslWant &q : w) if ((int)g_islCars.size() < want) SpawnIslandCar(mp, q);
}

// ------------------------------------------------ people
static Vec3 WalkPt(int n) { return V3(ISL_WALK[n].x, ISL_WALK[n].y, ISL_WALK[n].z); }
static void IslCrossings() {      // which walk ways cross a road
    auto side = [](float ax, float ay, float bx, float by, float cx, float cy) { return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax); };
    for (int n = 0; n < ISL_CNT(ISL_WALK); ++n) for (int k = 0; k < 5; ++k) {
        int m = ISL_WALK[n].to[k]; if (m < 0) break; const IslWalk &a = ISL_WALK[n], &b = ISL_WALK[m];
        for (const IslEdge &e : ISL_EDGES) {
            if (std::fabs(e.x0 - a.x) > 60.f || std::fabs(e.y0 - a.y) > 60.f) continue;
            if (side(a.x, a.y, b.x, b.y, e.x0, e.y0) * side(a.x, a.y, b.x, b.y, e.x1, e.y1) < 0 && side(e.x0, e.y0, e.x1, e.y1, a.x, a.y) * side(e.x0, e.y0, e.x1, e.y1, b.x, b.y) < 0) { g_islCross.insert(n * 8 + k); break; }
        }
    }
    Log("island life: %d road ways, %d walk points (%d crossings), %d seats", ISL_CNT(ISL_EDGES), ISL_CNT(ISL_WALK), (int)g_islCross.size(), ISL_CNT(ISL_SEATS));
}
static bool IslCarComing(const Vec3 &a, const Vec3 &b) {     // a moving car near the crossing
    Vec3 m = V3((a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2);
    int v = N<int>(N_GET_CLOSEST_VEHICLE, m.x, m.y, m.z, 22.f, 0, 70);
    if (!v && MyVehicle() && Dist2(Pos(MyVehicle()), m) < 22.f) v = MyVehicle();
    return v && N<float>(N_GET_ENTITY_SPEED, v) > 2.5f;
}
static void WalkOn(IslPed &p, int now) {
    const IslWalk &w = ISL_WALK[p.node]; int opt[5], n = 0;
    for (int k = 0; k < 5 && w.to[k] >= 0; ++k) if (w.to[k] != p.prev) opt[n++] = k;
    int k = n ? opt[Rand(n)] : -1;
    if (n > 1) { int least = 99; for (int q = 0, r = Rand(n); q < n; ++q) { int o = opt[(q + r) % n], m = w.to[o], c = 0; for (auto &e : g_islPeds) c += e.kind != IP_SEAT && e.ped != p.ped && (e.node == m || e.prev == m); if (c < least) { least = c; k = o; } } }      // the emptier way
    if (p.fear > now) {                    // away from the danger
        float best = -1.f; for (int q = 0; q < 5 && w.to[q] >= 0; ++q) { float d = Dist2(WalkPt(w.to[q]), g_islScareAt); if (d > best) { best = d; k = q; } }
    }
    int next = k < 0 ? p.prev : w.to[k]; if (next < 0) return;
    if (k >= 0 && p.fear < now && g_islCross.count(p.node * 8 + k) && IslCarComing(WalkPt(p.node), WalkPt(next))) { N(N_TASK_STAND_STILL, p.ped, 1500); p.until = now + 1200; p.lastMove = now; return; }   // looks before crossing
    p.prev = p.node; p.node = next; Vec3 t = WalkPt(next); float j = ISL_WALK[next].zone == IZ_BEACH ? 2.f : 0.6f;
    t.x += (Rand(100) - 50) * 0.02f * j; t.y += (Rand(100) - 50) * 0.02f * j;
    N(N_TASK_GO_STRAIGHT_TO_COORD, p.ped, t.x, t.y, t.z, p.fear > now ? 3.f : p.kind == IP_JOG ? 2.f : 1.f, -1, 40000.f, 0.5f);
    p.until = 0;
}
static bool IslSeatOk(int kind, int hour, bool rain) {
    if (kind == IS_LOUNGER || kind == IS_TOWEL) return hour >= 8 && hour < 20 && !rain;
    if (kind == IS_CHAIR || kind == IS_STOOL || kind == IS_STALL) return (hour >= 8 || hour < 2) && !(rain && kind != IS_STOOL);
    return !rain;
}
static float g_sitUp[7] = {0.f, 0.f, 0.1f, 0.f, 0.f, 0.f, 0.f};      // the scenario's origin over the seat (`gaprobe`)
// the floor under a seat (acts_data.h has it: same furniture, same place)
static float IslFloor(const IslSeat &s) { static std::map<int, float> known; int i = (int)(&s - ISL_SEATS); auto k = known.find(i); if (k != known.end()) return k->second; float b = .35f, f = s.z - .47f; for (const GAct &a : GACTS) if (std::fabs(a.z - s.z) < .4f && std::hypot(a.x - s.x, a.y - s.y) < b) { b = std::hypot(a.x - s.x, a.y - s.y); f = a.fl; } return known[i] = f; }
static bool SeatPed(int ped, float x, float y, float z, float r);      // Activities.inc
static void IslSit(int ped, const IslSeat &s) {      // z = the seat itself (Seats.cs); for towels, telescopes and stalls the prop's origin
    static const char *SUN[] = {"WORLD_HUMAN_SUNBATHE", "WORLD_HUMAN_SUNBATHE_BACK"};
    float a = s.h / 57.2958f, fx = std::sin(a), fy = -std::cos(a), z = s.kind == IS_BENCH ? std::max(s.z, IslFloor(s) + 0.48f) + g_sitUp[s.kind] : s.z + g_sitUp[s.kind];      // low seats: the shoes on the ground, not in it
           // f: the furniture's front (-Y of the model)
    float h = s.h + 180.f;
    if (s.kind == IS_LOUNGER && SeatPed(ped, s.x, s.y, s.z, 0.4f)) return;
    if (s.kind == IS_LOUNGER && NB(N<int>(N_DOES_SCENARIO_EXIST_IN_AREA, s.x, s.y, s.z + 0.3f, 0.9f, 1))) { N(N_TASK_USE_NEAREST_SCENARIO_TO_COORD_WARP, ped, s.x, s.y, s.z + 0.3f, 1.2f, -1); return; }   // the sunbed's own place
    switch (s.kind) {
    case IS_TOWEL: N(N_TASK_START_SCENARIO_AT_POSITION, ped, SUN[Rand(2)], s.x, s.y, z, s.h, 0, 0, 1); break;
    case IS_LOUNGER: N(N_TASK_START_SCENARIO_AT_POSITION, ped, "PROP_HUMAN_SEAT_SUNLOUNGER", s.x, s.y, z, h, 0, 1, 1); break;
    case IS_TELESCOPE: N(N_TASK_START_SCENARIO_AT_POSITION, ped, "WORLD_HUMAN_BINOCULARS", s.x - fx * 0.7f, s.y - fy * 0.7f, s.z + 0.12f, h + 180.f, 0, 0, 1); break;
    case IS_STALL: N(N_TASK_START_SCENARIO_AT_POSITION, ped, "WORLD_HUMAN_STAND_IMPATIENT", s.x - fx * 1.1f, s.y - fy * 1.1f, s.z + 1.f, s.h + 180.f, 0, 0, 1); break;
    // the chair and bar scenarios never start on furniture that is not the game's own: people stood in their stools, shoes under the floor
    default: if (SeatPed(ped, s.x, s.y, s.z, 0.4f)) break; N(N_TASK_START_SCENARIO_AT_POSITION, ped, "PROP_HUMAN_SEAT_BENCH", s.x, s.y, z, h, 0, 1, 1); break;
    }
}
static int IslMakePed(uint32_t m, const Vec3 &p, float h) {
    int ped = N<int>(N_CREATE_PED, 4, m, p.x, p.y, p.z + 0.2f, h, 0, 0); if (!ped) return 0;
    N(N_SET_PED_RANDOM_COMPONENT_VARIATION, ped, 0); N(N_SET_PED_KEEP_TASK, ped, 1);
    N(N_SET_PED_PATH_CAN_USE_CLIMBOVERS, ped, 0); N(N_SET_PED_CONFIG_FLAG, ped, 42, 1);
    return ped;
}
// people already round that place (seated: the ones on seats): nobody else joins a full spot
static int IslCrowd(const Vec3 &at, float r, bool seated) { int n = 0; for (auto &p : g_islPeds) if (Exists(p.ped) && (!seated || p.kind == IP_SEAT) && (Dist2(Pos(p.ped), at) < r || (!seated && p.kind != IP_SEAT && p.node >= 0 && Dist2(WalkPt(p.node), at) < r * 0.6f))) n += p.pal && !seated ? 2 : 1; return n; }
static void SpawnIslandPed(const Vec3 &mp, IslWant &w) {
    int hour = N<int>(N_GET_CLOCK_HOURS); bool rain = N<float>(N_GET_RAIN_LEVEL) > 0.15f;
    if (w.at < 0) {
        int sat = 0; for (auto &p : g_islPeds) sat += p.kind == IP_SEAT; bool seat = Rand(100) < 40 && sat < 13; w.kind = IP_WALK;
        for (int k = 0; k < 40 && w.at < 0; ++k) {
            if (seat) {
                int i = Rand(ISL_CNT(ISL_SEATS)); const IslSeat &s = ISL_SEATS[i]; float d = Dist2(V3(s.x, s.y, 0), mp);
                if (d < 22.f || d > 130.f || std::fabs(s.z - mp.z) > 25.f || !IslSeatOk(s.kind, hour, rain)) continue;
                bool used = false; for (auto &p : g_islPeds) used |= p.seat == i;
                bool sun = s.kind == IS_LOUNGER || s.kind == IS_TOWEL; used |= IslCrowd(V3(s.x, s.y, s.z), sun ? 7.f : 9.f, true) >= 2;      // two at a table, not a crowd
                if (!used) { w.at = i; w.kind = IP_SEAT; }
            } else {
                int i = Rand(ISL_CNT(ISL_WALK)); float d = Dist2(WalkPt(i), mp);
                if (d < 40.f || d > 170.f) continue;
                if (ISL_WALK[i].zone == IZ_BEACH && (hour < 7 || hour > 21) && Rand(4)) continue;
                if (IslCrowd(WalkPt(i), 16.f, false) >= 2) continue;
                w.at = i;
            }
        }
        if (w.at < 0) return;
        int z = w.kind == IP_SEAT ? ISL_SEATS[w.at].zone : ISL_WALK[w.at].zone, sk = w.kind == IP_SEAT ? ISL_SEATS[w.at].kind : -1;
        const char **l = sk == IS_LOUNGER || sk == IS_TOWEL ? IPL_BEACH : ISL_ZPEDS[z];
        if (sk < 0 && Rand(100) < (hour >= 6 && hour < 11 ? 30 : 12)) { w.kind = IP_JOG; l = IPL_SPORT; }
        w.m = Joaat(IslPick(l)); w.m2 = w.kind == IP_WALK ? Joaat(IslPick(Rand(100) < 25 && !rain ? IPL_DOGS : l)) : w.m; w.since = Now();
    }
    if (!IslReady(w)) return;
    IslWant k = w; w = IslWant(); int now = Now();
    if (k.kind == IP_SEAT) {
        const IslSeat &s = ISL_SEATS[k.at]; Vec3 p = V3(s.x, s.y, s.z);
        if (!IslSeen(p, 1.f, 60.f) && Dist2(p, mp) > 14.f) if (int ped = IslMakePed(k.m, p, s.h)) {
            IslSit(ped, s); IslPed ip; ip.ped = ped; ip.kind = IP_SEAT; ip.seat = k.at; ip.lastPos = p; ip.lastMove = now; IslShare(ped); g_islPeds.push_back(ip);
        }
    } else {
        Vec3 p = WalkPt(k.at); p.z = GroundAt(p.x, p.y, p.z + 2.f, p.z - 0.3f) + 1.f;
        if (!IslSeen(p, 1.f, 75.f) && Dist2(p, mp) > 20.f) if (int ped = IslMakePed(k.m, p, (float)Rand(360))) {
            IslPed ip; ip.ped = ped; ip.kind = k.kind; ip.node = k.at; ip.lastPos = p; ip.lastMove = now;
            if (k.kind == IP_WALK && Rand(100) < 38) {      // company: a friend beside them, or the dog
                bool dog = false; for (const char **d = IPL_DOGS; *d; ++d) dog |= Joaat(*d) == k.m2;
                int pal = N<int>(N_CREATE_PED, dog ? 28 : 4, k.m2, p.x + 0.9f, p.y + 0.4f, p.z, 0.f, 0, 0);
                if (pal) { if (!dog) N(N_SET_PED_RANDOM_COMPONENT_VARIATION, pal, 0); N(N_TASK_FOLLOW_TO_OFFSET_OF_ENTITY, pal, ped, dog ? 0.8f : 0.95f, dog ? 0.7f : 0.1f, 0.f, 1.3f, -1, 0.6f, 1); N(N_SET_PED_KEEP_TASK, pal, 1); ip.pal = pal; IslShare(pal); }
            }
            WalkOn(ip, now); IslShare(ped); g_islPeds.push_back(ip);
        }
    }
    N(N_SET_MODEL_AS_NO_LONGER_NEEDED, k.m); N(N_SET_MODEL_AS_NO_LONGER_NEEDED, k.m2);
}
static void IslPeopleTick(const Vec3 &mp, int now) {
    static const char *PAUSE[] = {"WORLD_HUMAN_STAND_MOBILE", "WORLD_HUMAN_TOURIST_MOBILE", "WORLD_HUMAN_TOURIST_MAP", "WORLD_HUMAN_SMOKING", "WORLD_HUMAN_AA_COFFEE", "WORLD_HUMAN_HANG_OUT_STREET", "WORLD_HUMAN_DRINKING"};
    // shots, a drawn gun aimed at somebody, explosions: people run
    int me = Me(); int aimed = 0;
    if (NB(N<int>(N_IS_PED_SHOOTING, me)) || NB(N<int>(N_IS_EXPLOSION_IN_SPHERE, -1, mp.x, mp.y, mp.z, 60.f))) { g_islScare = now + 9000; g_islScareAt = mp; }
    else if (NB(N<int>(N_GET_ENTITY_PLAYER_IS_FREE_AIMING_AT, N<int>(N_PLAYER_ID), &aimed)) && Exists(aimed) && NB(N<int>(N_IS_ENTITY_A_PED, aimed))) { g_islScare = now + 5000; g_islScareAt = mp; }
    for (size_t i = 0; i < g_islPeds.size();) {
        IslPed &p = g_islPeds[i];
        if (!Exists(p.ped) || Dead(p.ped)) { IslForget(p.pal, true); IslForget(p.ped, true); g_islPeds.erase(g_islPeds.begin() + i); continue; }
        Vec3 pp = Pos(p.ped); float d = Dist2(pp, mp);
        if (d > 230.f || pp.z < -3.f) { if (p.pal) IslDrop(p.pal, true); IslDrop(p.ped, true); g_islPeds.erase(g_islPeds.begin() + i); continue; }
        if (g_islScare > now && Dist2(pp, g_islScareAt) < 45.f && p.fear < now) {
            p.fear = now + 12000 + Rand(6000);
            N(N_PLAY_PED_AMBIENT_SPEECH_NATIVE, p.ped, "GENERIC_FRIGHTENED_HIGH", "SPEECH_PARAMS_FORCE_SHOUTED", 0);
            if (p.kind == IP_SEAT) { float b = 1e9f; for (int n = 0; n < ISL_CNT(ISL_WALK); ++n) { float q = Dist2(WalkPt(n), pp); if (q < b) { b = q; p.node = n; } } p.kind = IP_WALK; p.seat = -1; N(N_CLEAR_PED_TASKS, p.ped); Vec3 t = WalkPt(p.node); N(N_TASK_GO_STRAIGHT_TO_COORD, p.ped, t.x, t.y, t.z, 3.f, -1, 40000.f, 0.5f); }
            else { std::swap(p.node, p.prev); if (p.node < 0) p.node = p.prev; WalkOn(p, now); }
        }
        if (p.kind == IP_SEAT) { ++i; continue; }
        if (Dist(pp, p.lastPos) > 0.5f) { p.lastPos = pp; p.lastMove = now; }
        if (p.until) {
            if (now > p.until) { p.until = 0; p.lastMove = now; WalkOn(p, now); }
        } else if (Dist2(pp, WalkPt(p.node)) < (ISL_WALK[p.node].zone == IZ_BEACH ? 3.2f : 2.f)) {
            if (p.kind == IP_WALK && p.fear < now && !p.pal && Rand(100) < 9 && !g_islCross.count(p.node * 8) && IslCrowd(pp, 9.f, false) <= 1) { N(N_TASK_START_SCENARIO_IN_PLACE, p.ped, PAUSE[Rand(ISL_CNT(PAUSE))], 0, 1); p.until = now + 12000 + Rand(20000); }
            else WalkOn(p, now);
        } else if (now - p.lastMove > 5000) {      // held up: on towards the target again, or back the way they came
            p.lastMove = now; if (p.prev >= 0 && Rand(2)) std::swap(p.node, p.prev);
            Vec3 t = WalkPt(p.node); N(N_TASK_GO_STRAIGHT_TO_COORD, p.ped, t.x, t.y, t.z, p.kind == IP_JOG ? 2.f : 1.f, -1, 40000.f, 0.5f);
        }
        ++i;
    }
    int hour = N<int>(N_GET_CLOCK_HOURS), want = hour >= 2 && hour < 6 ? 12 : hour >= 22 || hour < 2 ? 24 : 32;
    want = std::max(6, std::min(want, want + 10 - IslOthers(mp, true)));
    static IslWant w[3]; for (IslWant &q : w) if ((int)g_islPeds.size() < want) SpawnIslandPed(mp, q);
}

// ------------------------------------------------ the airport: one plane at a time lands, taxis in, waits, taxis out and takes off
enum { IF_NONE, IF_LAND, IF_TAXIIN, IF_STAND, IF_PUSH, IF_TAXIOUT, IF_LINEUP, IF_ROLL, IF_CLIMB };
static struct { int veh = 0, ped = 0, state = IF_NONE, wp = 0, t = 0, next = 0, stand = 0, stuck = 0; float speed = 0; Vec3 last{}, from{}, to{}; float face = -1.f; int faceT = 0; } g_islFl;   // to: where it taxies, face: then turns to this heading
static const char *IF_NAMES[] = {"none", "landing", "taxi in", "stand", "push back", "taxi out", "line up", "roll", "climb"};
ISL_L(IFL_PLANES, "luxor", "shamal", "velum", "vestra", "nimbus", "mammatus", "dodo", "velum");
static void FlightState(int s) { g_islFl.state = s; g_islFl.t = Now(); g_islFl.wp = 0; g_islFl.stuck = Now(); g_islFl.face = -1.f; if (s == IF_TAXIIN || s == IF_TAXIOUT || s == IF_LINEUP) { g_islFl.to = Vec3{}; g_islFl.speed = N<float>(N_GET_ENTITY_SPEED, g_islFl.veh); } Log("island flight: %s", IF_NAMES[s]); }
static void FlightEnd() { Log("island flight: over (was %s wp %d, %d s)", IF_NAMES[g_islFl.state], g_islFl.wp, (Now() - g_islFl.t) / 1000); if (Exists(g_islFl.veh) && MyVehicle() == g_islFl.veh) { ForgetEntity(g_islFl.ped); ForgetEntity(g_islFl.veh); } else { DeleteEntity(g_islFl.ped); DeleteEntity(g_islFl.veh); } g_islFl.state = IF_NONE; g_islFl.next = Now() + 25000 + Rand(35000); }
static std::string g_islTestPlane;      // cmd islfly <model>: that plane lands next, now
static bool FlightSpawn(bool landing) {
    if (!g_islTestPlane.empty()) landing = true;
    static IslWant w; if (w.at < 0) { w.at = 0; w.m = g_islTestPlane.empty() ? Joaat(IslPick(IFL_PLANES)) : Joaat(g_islTestPlane.c_str()); w.m2 = Joaat("s_m_m_pilot_01"); w.since = Now(); } if (!IslReady(w)) return false; IslWant k = w; w = IslWant();
    g_islTestPlane.clear(); const float *a = ISL_RWY[0]; g_islFl.stand = Rand(ISL_CNT(ISL_STANDS)); const float *s = ISL_STANDS[g_islFl.stand]; float r = a[3] / 57.2958f, dx = -std::sin(r), dy = std::cos(r);
    Vec3 p = landing ? V3(a[0] - dx * 1500.f, a[1] - dy * 1500.f, a[2] + 95.f) : V3(s[0], s[1], s[2] + 1.f);
    if (!landing && (IslSeen(p, 8.f, 400.f) || IslAnyVehicle(p, 8.f))) return false;
    int v = N<int>(N_CREATE_VEHICLE, k.m, p.x, p.y, p.z, landing ? a[3] : s[3], 0, 0, 0); if (!v) return false;
    N(N_SET_ENTITY_AS_MISSION_ENTITY, v, 1, 1); int q = N<int>(N_CREATE_PED_INSIDE_VEHICLE, v, 4, k.m2, -1, 0, 0); if (!q) { DeleteEntity(v); return false; }
    N(N_SET_ENTITY_AS_MISSION_ENTITY, q, 1, 1); N(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, q, 1); N(N_SET_PED_KEEP_TASK, q, 1); N(N_SET_MODEL_AS_NO_LONGER_NEEDED, k.m); N(N_SET_MODEL_AS_NO_LONGER_NEEDED, k.m2);
    N(N_SET_ENTITY_LOAD_COLLISION_FLAG, v, 1, 0); N(N_SET_VEHICLE_ENGINE_ON, v, 1, 1, 0); g_islFl.veh = v; g_islFl.ped = q; g_islFl.last = p;
    if (landing) {
        N(N_SET_VEHICLE_FORWARD_SPEED, v, 48.f); N(N_CONTROL_LANDING_GEAR, v, 0);
        IslShare(q); IslShare(v); N(N_SET_ENTITY_COLLISION, v, 0, 0); FlightState(IF_LAND);      // solid again over the threshold: a treetop must not bring it down
    } else { N<int>(N_SET_VEHICLE_ON_GROUND_PROPERLY, v, 5.0f); FlightState(IF_STAND); g_islFl.t = Now() - 40000; }
    return true;
}
static int g_islFl_veh() { return g_islFl.veh; }
// Along the points, then (face) round to its stand's heading; true at the end. IslFlightFrame steers: the game's own taxi task misses the points of an apron this small
static bool FlightTaxi(const float (*pts)[4], int n, bool face) {
    auto &f = g_islFl; Vec3 p = Pos(f.veh);
    if (f.wp == 0) { N(N_CLEAR_PED_TASKS, f.ped); f.wp = 1; }
    const float *t = pts[f.wp - 1]; f.to = V3(t[0], t[1], t[2]);
    if (f.face >= 0) return std::fabs(std::remainder(N<float>(N_GET_ENTITY_HEADING, f.veh) - f.face, 360.f)) < 5.f || Now() - f.faceT > 12000;
    if (Dist2(p, f.to) > (f.wp == n ? 3.f : 7.f)) return false;
    if (f.wp < n) { ++f.wp; return false; }
    if (!face) return true;
    f.face = t[3]; f.faceT = Now(); return false;
}
static float FlightAlong(const Vec3 &p) { const float *a = ISL_RWY[0]; float r = a[3] / 57.2958f; return -(p.x - a[0]) * std::sin(r) + (p.y - a[1]) * std::cos(r); }      // metres down the runway
static void FlightLevel(float turn) {      // wings and nose level (3 degrees either way), turning
    int v = g_islFl.veh; float h = N<float>(N_GET_ENTITY_HEADING, v) / 57.2958f, c = std::cos(h), s = std::sin(h);
    auto lean = [](float a) { return std::fabs(a) < 3.f ? 0.f : -(a - (a > 0 ? 3.f : -3.f)) / 57.2958f * 3.f; };
    float p = lean(N<float>(N_GET_ENTITY_PITCH, v)), q = lean(N<float>(N_GET_ENTITY_ROLL, v));
    N(N_SET_ENTITY_ANGULAR_VELOCITY, v, c * p - s * q, s * p + c * q, turn);
}
// Rolls it over the ground at that speed (- = backwards), turning: level and never upwards, or its wings would lift it
static void FlightRoll(float speed, float turn) {
    float h = N<float>(N_GET_ENTITY_HEADING, g_islFl.veh) / 57.2958f; Vec3 now = N<Vec3>(N_GET_ENTITY_VELOCITY, g_islFl.veh);
    N(N_SET_ENTITY_VELOCITY, g_islFl.veh, -std::sin(h) * speed, std::cos(h) * speed, std::min(now.z, -0.15f)); FlightLevel(turn);
}
static float FlightTurn(float x, float y) {      // radians left (+) or right to that point
    auto &f = g_islFl; Vec3 p = Pos(f.veh); return std::remainder(std::atan2(-(x - p.x), y - p.y) * 57.2958f - N<float>(N_GET_ENTITY_HEADING, f.veh), 360.f) / 57.2958f;
}
static void IslFlightTick(const Vec3 &mp, int now) {
    auto &f = g_islFl; float d = Dist2(mp, V3(ISL_RWY[0][0] + 180.f, ISL_RWY[0][1] + 180.f, 0));
    if (f.state == IF_NONE) { if (d < 650.f && now > f.next && !g_mActive) { static int turn = Rand(2); if (FlightSpawn(turn & 1)) ++turn; } return; }
    if (!Exists(f.veh) || Dead(f.veh) || !Exists(f.ped) || Dead(f.ped) || MyVehicle() == f.veh || d > 2600.f) { FlightEnd(); return; }
    Vec3 p = Pos(f.veh); float sp = N<float>(N_GET_ENTITY_SPEED, f.veh); if (Dist(p, f.last) > 3.f) { f.last = p; f.stuck = now; }
    bool stuck = now - f.stuck > 30000;
    switch (f.state) {
    case IF_LAND:
        if (FlightAlong(p) > 230.f) FlightState(IF_TAXIIN);
        else if (now - f.t > 90000 || p.z < 1.f || stuck) FlightEnd();
        break;
    case IF_TAXIIN: {
        static float pts[8][4]; int n = ISL_CNT(ISL_TAXIIN); memcpy(pts, ISL_TAXIIN, sizeof ISL_TAXIIN); memcpy(pts[n], ISL_STANDIN[f.stand], sizeof ISL_STANDIN[0]); memcpy(pts[n + 2], ISL_STANDS[f.stand], sizeof pts[0]);
        if (FlightTaxi(pts, n + 3, true)) { N(N_CLEAR_PED_TASKS, f.ped); N(N_SET_VEHICLE_HANDBRAKE, f.veh, 1); N(N_SET_VEHICLE_ENGINE_ON, f.veh, 0, 0, 0); FlightState(IF_STAND); }
        else if (stuck) FlightEnd();
        break; }
    case IF_STAND: if (now - f.t > 55000) { N(N_SET_VEHICLE_HANDBRAKE, f.veh, 0); N(N_SET_VEHICLE_ENGINE_ON, f.veh, 1, 0, 0); FlightState(IF_PUSH); f.from = p; } break;
    case IF_PUSH: if (Dist2(p, f.from) > 25.f && std::fabs(std::remainder(N<float>(N_GET_ENTITY_HEADING, f.veh) - ISL_TAXIHDG, 360.f)) < 8.f) FlightState(IF_TAXIOUT); else if (now - f.t > 45000) FlightEnd(); break;
    case IF_TAXIOUT: if (FlightTaxi(ISL_TAXIOUT, ISL_CNT(ISL_TAXIOUT), false)) FlightState(IF_LINEUP); else if (stuck) FlightEnd(); break;
    case IF_LINEUP: {      // onto the centre line, nose along the runway
        const float *a = ISL_RWY[0]; float r = a[3] / 57.2958f, dx = -std::sin(r), dy = std::cos(r), along = (p.x - a[0]) * dx + (p.y - a[1]) * dy + 32.f; f.to = V3(a[0] + dx * along, a[1] + dy * along, a[2]);
        float dh = std::fabs(std::remainder(N<float>(N_GET_ENTITY_HEADING, f.veh) - a[3], 360.f)), off = std::fabs((p.x - a[0]) * dy - (p.y - a[1]) * dx);
        if (dh < 4.f && off < 2.5f) { Vec3 q = V3(a[0] + dx * 2500.f, a[1] + dy * 2500.f, 260.f); N(N_TASK_PLANE_MISSION, f.ped, f.veh, 0, 0, q.x, q.y, q.z, 4, 70.f, 60.f, a[3], 300.f, 120.f, 0); f.speed = sp; FlightState(IF_ROLL); }
        else if (stuck) FlightEnd();
        break; }
    case IF_ROLL: if (NB(N<int>(N_IS_ENTITY_IN_AIR, f.veh)) && p.z > ISL_RWY[0][2] + 12.f) { N(N_CONTROL_LANDING_GEAR, f.veh, 1); FlightState(IF_CLIMB); } else if (now - f.t > 45000 || p.z < 1.f) FlightEnd(); break;
    case IF_CLIMB: if (Dist2(p, mp) > 1500.f || now - f.t > 60000 || p.z < 1.f) FlightEnd(); break;
    }
}
// While it rolls: full power down the centre line (the game's pilots do not take off on their own from a scripted taxi)
static void IslFlightFrame() {
    auto &f = g_islFl; if (!Exists(f.veh)) return;
    if (f.state == IF_LAND) {      // down a 3.5 degree slope to 40 m past the threshold, then brakes along the centre line (GTA's own landing task floats past the end of a strip this short)
        const float *a = ISL_RWY[0]; float r = a[3] / 57.2958f, dx = -std::sin(r), dy = std::cos(r), dt = N<float>(N_GET_FRAME_TIME); Vec3 p = Pos(f.veh);
        float left = 40.f - FlightAlong(p), off = (p.x - a[0]) * dy - (p.y - a[1]) * dx, side = std::clamp(-off * 0.3f, -3.f, 3.f), vz;      // off: metres to the right of it
        if (left < 34.f && NB(N<int>(N_GET_ENTITY_COLLISION_DISABLED, f.veh))) N(N_SET_ENTITY_COLLISION, f.veh, 1, 1);
        if (left > 0) { f.speed = std::clamp(28.f + left * 0.015f, 28.f, 48.f); vz = std::clamp((a[2] + 1.3f + left * 0.062f - p.z) * 0.8f - f.speed * 0.062f, -7.f, 3.f); }
        else { f.speed = std::max(9.f, f.speed - 2.8f * dt); vz = NB(N<int>(N_IS_ENTITY_IN_AIR, f.veh)) ? -1.5f : std::min(N<Vec3>(N_GET_ENTITY_VELOCITY, f.veh).z, -0.15f); }
        FlightLevel(std::clamp(std::remainder(a[3] - N<float>(N_GET_ENTITY_HEADING, f.veh), 360.f) / 57.2958f, -0.3f, 0.3f));
        N(N_SET_ENTITY_VELOCITY, f.veh, dx * f.speed + dy * side, dy * f.speed - dx * side, vz); return;
    }
    if (f.state == IF_PUSH) {      // pushed straight back between its neighbours, then round onto the taxiway, nose towards the runway's start
        float back = Dist2(Pos(f.veh), f.from), turn = back > 25.f ? std::remainder(ISL_TAXIHDG - N<float>(N_GET_ENTITY_HEADING, f.veh), 360.f) / 57.2958f : 0.f;
        FlightRoll(-2.4f, std::clamp(turn, -0.2f, 0.2f)); return;
    }
    if (f.state == IF_TAXIIN || f.state == IF_TAXIOUT || f.state == IF_LINEUP) {
        if (f.to.x == 0.f) return;
        float turn = f.face >= 0 ? std::remainder(f.face - N<float>(N_GET_ENTITY_HEADING, f.veh), 360.f) / 57.2958f : FlightTurn(f.to.x, f.to.y), d = Dist2(Pos(f.veh), f.to), dt = N<float>(N_GET_FRAME_TIME);
        float want = f.face >= 0 ? 0.45f : std::fabs(turn) > 0.35f ? 4.f : std::min(8.5f, 2.f + d * 0.35f);
        f.speed += std::clamp(want - f.speed, -3.5f * dt, 1.8f * dt); float w = std::clamp(turn * 1.1f, -0.42f, 0.42f); if (f.face >= 0 && std::fabs(w) < 0.16f) w = w < 0 ? -0.16f : 0.16f;      // less than that and the tyres hold it
        FlightRoll(f.speed, w); return;
    }
    if (f.state != IF_ROLL) return;
    float sp = N<float>(N_GET_ENTITY_SPEED, f.veh); if (NB(N<int>(N_IS_ENTITY_IN_AIR, f.veh)) || sp > 58.f) return;
    f.speed = std::max(sp, f.speed) + 7.5f * N<float>(N_GET_FRAME_TIME); if (f.speed < 58.f) N(N_SET_VEHICLE_FORWARD_SPEED, f.veh, f.speed);
    if (f.speed < 34.f) { const float *a = ISL_RWY[0]; float r = a[3] / 57.2958f, dx = -std::sin(r), dy = std::cos(r); Vec3 p = Pos(f.veh); float along = (p.x - a[0]) * dx + (p.y - a[1]) * dy + 70.f; N(N_SET_ENTITY_ANGULAR_VELOCITY, f.veh, 0.f, 0.f, std::clamp(FlightTurn(a[0] + dx * along, a[1] + dy * along), -0.2f, 0.2f)); }
}

// ------------------------------------------------ the rest
static void SpawnPartyPed(const char *scenario, const Vec3 &p) {
    uint32_t m = Joaat(IslPick(Rand(2) ? IPL_BEACH : IPL_LUX)); if (!LoadModel(m)) return;
    int ped = N<int>(N_CREATE_PED, 4, m, p.x, p.y, p.z, (float)Rand(360), 0, 0); N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m); if (!ped) return;
    N(N_SET_ENTITY_AS_MISSION_ENTITY, ped, 1, 1); N(N_TASK_START_SCENARIO_IN_PLACE, ped, scenario, 0, 1); g_partyPeds.push_back(ped);
}
static void IslandStandsClear();
static void IslandLifeClear() {
    for (auto &c : g_islCars) { IslForget(c.mate, true); IslForget(c.ped, true); IslForget(c.veh, false); }
    for (auto &p : g_islPeds) { IslForget(p.pal, true); IslForget(p.ped, true); }
    for (int &v : g_islParked) if (v && v != g_personal && MyVehicle() != v) ForgetEntity(v); else v = 0;
    if (g_islFl.state != IF_NONE) FlightEnd();
    IslandStandsClear();
    g_islCars.clear(); g_islPeds.clear();
}
// Cars at the kerbs, planes on the apron and in the hangars (ISL_PARKED): the nearest ones stand there, out of sight they come and go
struct IslStand { int veh = 0; bool used = false, set = false; };
static IslStand g_islStand[ISL_CNT(ISL_PARKED)];
static int IslStandCount() { int n = 0; for (auto &q : g_islStand) n += q.veh != 0; return n; }
static void IslandStands(const Vec3 &mp, int now) {
    static Vec3 was{}; static int fresh = 0, want = -1, since = 0; if (Dist2(mp, was) > 90.f) fresh = now + 5000; was = mp;      // just got here (door, map travel): fill what is in view too
    float best = 1e9f; int pick = -1, cars = 0;
    for (int i = 0; i < ISL_CNT(ISL_PARKED); ++i) {
        const IslPark &k = ISL_PARKED[i]; IslStand &q = g_islStand[i]; Vec3 p = V3(k.x, k.y, k.z); float d = Dist2(mp, p); if (!q.veh && d > 480.f) { q.used = false; continue; }
        static bool air[ISL_CNT(ISL_PARKED)], known[ISL_CNT(ISL_PARKED)]; if (!known[i]) { known[i] = true; uint32_t m = Joaat(k.model); air[i] = NB(N<int>(N_IS_THIS_MODEL_A_PLANE, m)) || NB(N<int>(N_IS_THIS_MODEL_A_HELI, m)); }
        float in = air[i] ? 420.f : 125.f, out = air[i] ? 470.f : 175.f;
        if (q.veh) {
            cars += !air[i];
            if (!Exists(q.veh)) { q.veh = 0; q.used = d < out; continue; }
            if (MyVehicle() == q.veh || Dead(q.veh) || Dist2(Pos(q.veh), p) > 4.f) { if (LO().share) LO().share(q.veh, false); if (MyVehicle() == q.veh || q.veh == g_personal) q.veh = 0; else ForgetEntity(q.veh); q.used = true; continue; }
            if (!q.set && d < 150.f) { q.set = true; N<int>(N_SET_VEHICLE_ON_GROUND_PROPERLY, q.veh, 5.0f); }
            if (d > out) { IslDrop(q.veh, false); q.veh = 0; }
            continue;
        }
        if (d > out) q.used = false;
        if (q.used || d > in || d >= best || (now > fresh && d < in * 0.9f && IslSeen(p, 3.f, in))) continue;
        best = d; pick = i;
    }
    if (pick < 0) return;
    const IslPark &k = ISL_PARKED[pick]; IslStand &q = g_islStand[pick]; uint32_t m = Joaat(k.model); bool air = NB(N<int>(N_IS_THIS_MODEL_A_PLANE, m)) || NB(N<int>(N_IS_THIS_MODEL_A_HELI, m));
    if (!air && cars >= 14) return;
    if (IslAnyVehicle(V3(k.x, k.y, k.z), 2.5f)) { q.used = true; return; }      // another player's game already filled it
    if (want != pick) { want = pick; since = now; }
    if (!IslModel(m)) { if (now - since > 6000) q.used = true; return; }
    q.veh = N<int>(N_CREATE_VEHICLE, m, k.x, k.y, k.z, k.h, 0, 0, 0); N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m); q.set = false; if (!q.veh) { q.used = true; return; }
    N(N_SET_VEHICLE_ENGINE_ON, q.veh, 0, 1, 0); IslShare(q.veh);
}
static void IslandStandsClear() { for (auto &q : g_islStand) { if (q.veh && MyVehicle() != q.veh) IslDrop(q.veh, false); q = IslStand(); } }
static void IslandParked(const Vec3 &mp) {
    struct Spot { const float *p; const char *model; int colour; };
    static const Spot spots[2] = {{ISLAND_VILLACAR, "comet2", 55}, {ISLAND_PIEREND, "speeder", 111}};
    for (int i = 0; i < 2; ++i) {
        Vec3 p = V3(spots[i].p[0], spots[i].p[1], spots[i].p[2]);
        float d = Dist2(mp, p);
        if (!g_islParked[i] && d < 250.f) {
            uint32_t m = Joaat(spots[i].model);
            if (!IslModel(m)) continue;
            g_islParked[i] = N<int>(N_CREATE_VEHICLE, m, p.x, p.y, p.z, spots[i].p[3], 0, 0, 0);
            N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m);
            if (!g_islParked[i]) continue;
            N(N_SET_ENTITY_AS_MISSION_ENTITY, g_islParked[i], 1, 1);
            N(N_SET_VEHICLE_COLOURS, g_islParked[i], spots[i].colour, spots[i].colour);
            N(N_SET_VEHICLE_NUMBER_PLATE_TEXT, g_islParked[i], "NEON");
            if (i != 1) N<int>(N_SET_VEHICLE_ON_GROUND_PROPERLY, g_islParked[i], 5.0f);
        } else if (g_islParked[i] && d > 700.f && MyVehicle() != g_islParked[i]) ForgetEntity(g_islParked[i]);
    }
}
static void IslandLifeInfo() {       // cmd islinfo
    int moving = 0; for (auto &c : g_islCars) moving += Exists(c.veh) && N<float>(N_GET_ENTITY_SPEED, c.veh) > 2.f;
    int k[4] = {0}; int mv = 0; for (auto &p : g_islPeds) { ++k[p.kind]; mv += Exists(p.ped) && N<float>(N_GET_ENTITY_SPEED, p.ped) > 0.5f; }
    Log("island life: %d cars (%d moving), %d people (%d walk, %d jog, %d seated; %d moving), flight %s", (int)g_islCars.size(), moving, (int)g_islPeds.size(), k[IP_WALK], k[IP_JOG], k[IP_SEAT], mv, IF_NAMES[g_islFl.state]);
    for (auto &c : g_islCars) if (Exists(c.veh)) { Vec3 p = Pos(c.veh); Vec3 nd{}; float nh = 0; bool ok = NB(N<int>(N_GET_CLOSEST_VEHICLE_NODE_WITH_HEADING, p.x, p.y, p.z, &nd, &nh, 1, 3.f, 0.f)); Log("  %s zone %d at %.0f %.0f %.1f speed %.1f/%.1f, node %d at %.1f m", N<const char *>(N_GET_DISPLAY_NAME_FROM_VEHICLE_MODEL, N<int>(N_GET_ENTITY_MODEL, c.veh)), c.zone, p.x, p.y, p.z, N<float>(N_GET_ENTITY_SPEED, c.veh), c.speed, (int)ok, Dist2(nd, p)); }
    Log("  parked %d, others %d cars %d people", IslStandCount(), IslOthers(Pos(Me()), false), IslOthers(Pos(Me()), true));
    for (auto &q : g_islPeds) if (q.kind == IP_SEAT && Exists(q.ped)) { Vec3 p = Pos(q.ped); const IslSeat &t = ISL_SEATS[q.seat]; Log("  seat kind %d h %.0f at %.1f %.1f %.1f, ped %.1f %.1f %.1f h %.0f", t.kind, t.h, t.x, t.y, t.z, p.x, p.y, p.z, N<float>(N_GET_ENTITY_HEADING, q.ped)); }
    if (g_islFl.state && Exists(g_islFl.veh)) { Vec3 p = Pos(g_islFl.veh); Log("  flight %s wp %d at %.0f %.0f %.1f speed %.1f heading %.0f", IF_NAMES[g_islFl.state], g_islFl.wp, p.x, p.y, p.z, N<float>(N_GET_ENTITY_SPEED, g_islFl.veh), N<float>(N_GET_ENTITY_HEADING, g_islFl.veh)); }
}
static void IslandWaterTick(); static void LavaGlow(); static void LavaTick(const Vec3 &mp, int now); static void LavaFxStop();      // IslandWater.inc
static void IslandLifeTick() {
    if (!MapPack()) return;
    if (!g_islBlip) g_islBlip = CoordBlip(V3(ISLAND_CX, ISLAND_CY, 5.f), 90, 0, "Isla Neon", false);
    IslFlightFrame(); LavaGlow();
    int now = Now();
    if (now - g_islLast < 250) return;
    g_islLast = now;
    IslandWaterTick();
    Vec3 mp = Pos(Me()); static bool hot = false; if (IslandNear(mp, 2600.f)) { hot = true; LavaTick(mp, now); } else if (hot) { hot = false; LavaFxStop(); }
    if (g_partyEnds && now > g_partyEnds) { for (int &p : g_partyPeds) DeleteEntity(p); g_partyPeds.clear(); g_partyEnds = 0; }
    if (!g_optIsland || !IslandNear(mp, 500.f)) { if (!g_islCars.empty() || !g_islPeds.empty() || g_islFl.state) IslandLifeClear(); return; }
    static bool init = false;
    if (!init) {
        init = true; IslCrossings();
    }
    IslandParked(mp);
    if ((g_inside < 0 || PROPS[g_inside].type == T_VILLA) && !g_mActive) { IslTrafficTick(mp, now); IslPeopleTick(mp, now); IslandStands(mp, now); }
    IslFlightTick(mp, now);
}
