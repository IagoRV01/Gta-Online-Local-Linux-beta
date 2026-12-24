// ---------------------------------------------------------------- the places of deathmatches and survivals
// Ours (Deathmatch.inc, Survival.inc) go by their number; the ones the players made in the Creator (JobCreator.inc) and
// published come from the server as GoriOnline\Created\created-<id>.xml (LocalOnline keeps that folder up to date) and go by
// a number made from their id, the same on every game. 999 is the one being tested in the Creator.
//   <Deathmatch> or <Survival>: Name, Description, Author, Area (X Y Z), Radius, SpawnPoints/SpawnPoint (Position, Heading),
//   EnemyPoints/Vector3, Weapons/W ("pickup,x,y,z"), Props/P ("x,y,z,rx,ry,rz,hash,dynamic,tint"), Minutes, Loadout, Enemies,
//   Vehicles, Helicopters, Tod, Weather
struct JobPlace { const char *name; float x, y, z, r; };
struct JobWeapon { const char *name, *pickup, *weapon; int blip; };
static const JobWeapon JOB_WEAPONS[] = {
    {"Pistol", "PICKUP_WEAPON_PISTOL", "WEAPON_PISTOL", 156}, {"Combat Pistol", "PICKUP_WEAPON_COMBATPISTOL", "WEAPON_COMBATPISTOL", 156}, {"AP Pistol", "PICKUP_WEAPON_APPISTOL", "WEAPON_APPISTOL", 156},
    {"Pistol .50", "PICKUP_WEAPON_PISTOL50", "WEAPON_PISTOL50", 156}, {"Micro SMG", "PICKUP_WEAPON_MICROSMG", "WEAPON_MICROSMG", 159}, {"SMG", "PICKUP_WEAPON_SMG", "WEAPON_SMG", 159},
    {"Pump Shotgun", "PICKUP_WEAPON_PUMPSHOTGUN", "WEAPON_PUMPSHOTGUN", 158}, {"Sawed-Off Shotgun", "PICKUP_WEAPON_SAWNOFFSHOTGUN", "WEAPON_SAWNOFFSHOTGUN", 158},
    {"Assault Shotgun", "PICKUP_WEAPON_ASSAULTSHOTGUN", "WEAPON_ASSAULTSHOTGUN", 158}, {"Assault Rifle", "PICKUP_WEAPON_ASSAULTRIFLE", "WEAPON_ASSAULTRIFLE", 150},
    {"Carbine Rifle", "PICKUP_WEAPON_CARBINERIFLE", "WEAPON_CARBINERIFLE", 150}, {"Advanced Rifle", "PICKUP_WEAPON_ADVANCEDRIFLE", "WEAPON_ADVANCEDRIFLE", 150}, {"MG", "PICKUP_WEAPON_MG", "WEAPON_MG", 150},
    {"Combat MG", "PICKUP_WEAPON_COMBATMG", "WEAPON_COMBATMG", 150}, {"Sniper Rifle", "PICKUP_WEAPON_SNIPERRIFLE", "WEAPON_SNIPERRIFLE", 160}, {"Heavy Sniper", "PICKUP_WEAPON_HEAVYSNIPER", "WEAPON_HEAVYSNIPER", 160},
    {"Grenade Launcher", "PICKUP_WEAPON_GRENADELAUNCHER", "WEAPON_GRENADELAUNCHER", 157}, {"RPG", "PICKUP_WEAPON_RPG", "WEAPON_RPG", 157}, {"Minigun", "PICKUP_WEAPON_MINIGUN", "WEAPON_MINIGUN", 157},
    {"Grenade", "PICKUP_WEAPON_GRENADE", "WEAPON_GRENADE", 152}, {"Sticky Bomb", "PICKUP_WEAPON_STICKYBOMB", "WEAPON_STICKYBOMB", 152}, {"Molotov", "PICKUP_WEAPON_MOLOTOV", "WEAPON_MOLOTOV", 155},
    {"Knife", "PICKUP_WEAPON_KNIFE", "WEAPON_KNIFE", 154}, {"Baseball Bat", "PICKUP_WEAPON_BAT", "WEAPON_BAT", 151}, {"Health", "PICKUP_HEALTH_STANDARD", "", 153}, {"Body Armor", "PICKUP_ARMOUR_STANDARD", "", 175}};
static const int NJOB_WEAPONS = (int)(sizeof JOB_WEAPONS / sizeof *JOB_WEAPONS);
struct JobMap {
    int id = 0; std::string file, cid, name, desc, author; bool sv = false; JobPlace at{"", 0, 0, 0, 60};
    std::vector<std::pair<Vec3, float>> spawns; std::vector<Vec3> enemies; std::vector<std::pair<int, Vec3>> weapons; std::vector<RaceProp> props;
    int minutes = 10, loadout = 1, gang = 0, tod = 0, weather = 0; bool cars = true, helis = true; unsigned long long stamp = 0;
};
static std::map<int, JobMap> g_jobMaps;
static int g_jobMapsAt = -100000;
static const int JOB_TEST_ID = 999;
static struct { std::vector<int> objs, pickups, blips; std::vector<uint32_t> had; bool on = false; RaceRun world; } g_mapOn;   // what is standing now

static int JobMapId(const std::string &cid) { uint32_t h = 2166136261u; for (char c : cid) { h ^= (unsigned char)c; h *= 16777619u; } return 1000 + (int)(h % 1000000000u); }
static bool LoadJobMap(const std::string &path, JobMap &m) {
    std::string s;
    if (!ReadUtf8File(path, s)) return false;
    m = JobMap(); m.sv = s.find("<Survival>") != std::string::npos;
    if (!m.sv && s.find("<Deathmatch>") == std::string::npos) return false;
    auto num = [&](const char *tag, int def) { std::string v = XmlInner(s, tag); return v.empty() ? def : std::atoi(v.c_str()); };
    m.name = XmlInner(s, "Name"); m.desc = XmlInner(s, "Description"); m.author = XmlInner(s, "Author");
    Vec3 a = XmlVec(XmlInner(s, "Area"));
    m.at = {"", a.x, a.y, a.z, std::clamp((float)std::atof(XmlInner(s, "Radius").c_str()), 15.f, 300.f)};
    for (auto &sp : XmlAll(XmlInner(s, "SpawnPoints"), "SpawnPoint")) m.spawns.push_back({XmlVec(XmlInner(sp, "Position")), (float)std::atof(XmlInner(sp, "Heading").c_str())});
    for (auto &v : XmlAll(XmlInner(s, "EnemyPoints"), "Vector3")) m.enemies.push_back(XmlVec(v));
    for (auto &w : XmlAll(XmlInner(s, "Weapons"), "W")) {
        auto f = Split(w, ','); if (f.size() < 4) continue;
        for (int i = 0; i < NJOB_WEAPONS; ++i) if (f[0] == JOB_WEAPONS[i].pickup) m.weapons.push_back({i, V3((float)std::atof(f[1].c_str()), (float)std::atof(f[2].c_str()), (float)std::atof(f[3].c_str()))});
    }
    RacePropsShort(s, m.props);
    m.minutes = std::clamp(num("Minutes", 10), 5, 15); m.loadout = std::clamp(num("Loadout", 1), 0, 2); m.gang = std::clamp(num("Enemies", 0), 0, 4);
    m.cars = num("Vehicles", 1) != 0; m.helis = num("Helicopters", 1) != 0; m.tod = std::clamp(num("Tod", 0), 0, 3); m.weather = std::clamp(num("Weather", 0), 0, 6);
    return !m.name.empty() && (a.x != 0.f || a.y != 0.f);
}
// the published jobs' authors, from the server's list ("id|kind|title|author|rev|mine")
struct JobMade { std::string id, kind, title, author; bool mine = false; };
static std::vector<JobMade> JobsMade() {
    std::vector<JobMade> out;
    if (!LO().getCreations) return out;
    for (auto &l : Split(CoopFetch(LO().getCreations), '\n')) { auto f = Split(l, '|'); if (f.size() >= 6) out.push_back({f[0], f[1], f[2], f[3], f[5][0] == '1'}); }
    return out;
}
static void RefreshJobMaps() {
    if (Now() - g_jobMapsAt < 3000 || g_mapOn.on) return;
    g_jobMapsAt = Now();
    std::set<int> seen; seen.insert(JOB_TEST_ID);
    std::string dir = g_dir + "GoriOnline\\Created\\";
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW(Widen(dir + "created-*.xml").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            std::string file = Narrow(fd.cFileName), cid = file.substr(8, file.size() - 12);
            int id = JobMapId(cid);
            unsigned long long stamp = ((unsigned long long)fd.ftLastWriteTime.dwHighDateTime << 32 | fd.ftLastWriteTime.dwLowDateTime) + fd.nFileSizeLow;
            auto it = g_jobMaps.find(id);
            if (it != g_jobMaps.end() && it->second.stamp == stamp) { seen.insert(id); continue; }
            JobMap m;
            if (!LoadJobMap(dir + file, m)) continue;
            m.id = id; m.file = file; m.cid = cid; m.stamp = stamp;
            g_jobMaps[id] = m; seen.insert(id);
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    for (auto it = g_jobMaps.begin(); it != g_jobMaps.end();) if (!seen.count(it->first)) it = g_jobMaps.erase(it); else ++it;
}
static JobMap *JobMapOf(int id, bool sv) {
    auto it = g_jobMaps.find(id);
    if (it == g_jobMaps.end()) { RefreshJobMaps(); it = g_jobMaps.find(id); }
    if (it == g_jobMaps.end() || it->second.sv != sv) return nullptr;
    it->second.at.name = it->second.name.c_str();
    return &it->second;
}
static std::vector<int> JobMapIds(int own, bool sv) {   // ours, then the players'
    std::vector<int> v;
    for (int i = 0; i < own; ++i) v.push_back(i);
    RefreshJobMaps();
    for (auto &kv : g_jobMaps) if (kv.first != JOB_TEST_ID && kv.second.sv == sv) v.push_back(kv.first);
    return v;
}
// ---- the map's own things: its props, weapons, time of day and weather
static void JobMapOff() {
    if (!g_mapOn.on) return;
    for (int &o : g_mapOn.objs) DeleteEntity(o);
    for (int p : g_mapOn.pickups) N(N_REMOVE_PICKUP, p);
    for (int &b : g_mapOn.blips) RemoveBlip(b);
    for (const JobWeapon &w : JOB_WEAPONS) if (*w.weapon) {   // what was picked up stays there
        uint32_t h = Joaat(w.weapon);
        if (NB(N<int>(N_HAS_PED_GOT_WEAPON, Me(), h, 0)) && std::find(g_mapOn.had.begin(), g_mapOn.had.end(), h) == g_mapOn.had.end()) N(N_REMOVE_WEAPON_FROM_PED, Me(), h);
    }
    if (g_mapOn.world.worldHeld) RaceWorldRestore(g_mapOn.world);
    g_mapOn.objs.clear(); g_mapOn.pickups.clear(); g_mapOn.blips.clear(); g_mapOn.had.clear(); g_mapOn.on = false;
}
static void JobMapStand(int id, bool sv) {
    JobMapOff();
    JobMap *m = id >= JOB_TEST_ID ? JobMapOf(id, sv) : nullptr;
    if (!m) return;
    g_mapOn.on = true;
    for (const JobWeapon &w : JOB_WEAPONS) if (*w.weapon && NB(N<int>(N_HAS_PED_GOT_WEAPON, Me(), Joaat(w.weapon), 0))) g_mapOn.had.push_back(Joaat(w.weapon));
    PropsStand(m->props, g_mapOn.objs, nullptr);
    for (auto &w : m->weapons) {
        const JobWeapon &k = JOB_WEAPONS[w.first];
        int p = N<int>(N_CREATE_PICKUP, Joaat(k.pickup), w.second.x, w.second.y, w.second.z + 0.35f, 8, *k.weapon ? 60 : 100, 1, 0);
        if (!p) continue;
        N(N_SET_PICKUP_REGENERATION_TIME, p, 20000);
        g_mapOn.pickups.push_back(p);
        int b = CoordBlip(w.second, k.blip, 0, k.name, true); N(N_SET_BLIP_SCALE, b, 0.7f); g_mapOn.blips.push_back(b);
    }
    g_mapOn.world = RaceRun(); g_mapOn.world.opts.tod = m->tod; g_mapOn.world.opts.weather = m->weather; g_mapOn.world.opts.slip = false;
    if (m->tod || m->weather) RaceWorldApply(g_mapOn.world);
    Log("job map: %s by %s, %d props, %d weapons, %d starts", m->name.c_str(), m->author.c_str(), (int)g_mapOn.objs.size(), (int)g_mapOn.pickups.size(), (int)m->spawns.size());
}
