// ---------------------------------------------------------------- GTA Online's Creator
// Pause menu > ONLINE > Creator: Races, Deathmatches and Survivals of your own. As in Online: you fly a free camera over the
// map with the creator's menu at the left, whose Placement pages put things where the crosshair points (checkpoints, the
// starting grid, the 58 prop categories of Online's own creator, start points, weapons, the play area), then Test, Save and
// Publish. What you make is a draft in GoriOnline\Creator; a published job goes to the server (LocalOnline API v20), which
// hands it to every player: races as GoriOnline\Races\created-<id>.xml, the rest in GoriOnline\Created (JobMaps.inc).
// Only the author can update or delete it. Like Online's, a job has to be tested before it can be published.
#include "creator_props.h"   // generated: gta-local-online/tools/creator/gen_props.py
enum { JM_ROOT = 1270, JM_DETAILS, JM_PLACE, JM_GRID, JM_CPS, JM_PROPS, JM_AREA, JM_SPAWNS, JM_ENEMIES, JM_WEAPONS, JM_TRACKS, JM_LOAD, JM_LOADONE, JM_LAST };
enum { JK_RACE, JK_DM, JK_SV };
static const char *JC_KIND[] = {"Race", "Deathmatch", "Survival"}, *JC_KINDID[] = {"race", "deathmatch", "survival"}, *JC_YOUR[] = {"FMMC_ENDMTYPER2", "FMMC_ENDMTYPED2", "FMMC_ENDMTYPES3"};
static const int JC_MAX_PROPS = 400, JC_MAX_CPS = 80, JC_MAX_POINTS = 32;
struct JcClass { const char *name; std::vector<const char *> models; };
static const JcClass JC_CLASSES[] = {   // Online's vehicle classes for races, FMMC_VHL_*
    {"FMMC_VHL_0", {"issi2", "blista", "brioso", "panto", "prairie", "rhapsody", "dilettante", "club", "kanjo", "asbo", "weevil"}},
    {"FMMC_VHL_1", {"sentinel", "felon", "f620", "jackal", "oracle2", "exemplar", "windsor", "zion", "cogcabrio", "previon", "kanjosj"}},
    {"FMMC_VHL_2", {"schafter2", "tailgater", "fugitive", "intruder", "premier", "stanier", "superd", "glendale", "warrener", "tailgater2", "cinquemila"}},
    {"FMMC_VHL_3", {"dominator", "gauntlet", "buccaneer", "phoenix", "vigero", "ruiner", "sabregt", "blade", "dukes", "nightshade", "dominator3", "gauntlet4", "dominator7", "vigero2"}},
    {"FMMC_VHL_4", {"elegy2", "banshee", "comet2", "carbonizzare", "coquette", "feltzer2", "jester", "massacro", "ninef", "rapidgt", "sultan", "kuruma", "schafter3", "elegy", "italigto", "pariah", "jugular", "calico", "jester4", "comet6"}},
    {"FMMC_VHL_5", {"stinger", "ztype", "monroe", "jb700", "btype", "coquette2", "mamba", "turismo2", "infernus2", "torero", "casco", "cheetah2", "gt500"}},
    {"FMMC_VHL_6", {"zentorno", "adder", "entityxf", "t20", "osiris", "turismor", "infernus", "vacca", "cheetah", "reaper", "nero", "tempesta", "xa21", "vagner", "krieger", "emerus", "thrax", "ignus", "zeno"}},
    {"FMMC_VHL_7", {"baller2", "granger", "dubsta", "huntley", "rocoto", "serrano", "landstalker", "xls", "bjxl", "toros", "novak", "rebla"}},
    {"FMMC_VHL_8", {"sandking", "bifta", "bfinjection", "blazer", "dune", "rebel2", "mesa3", "brawler", "trophytruck", "kalahari", "dubsta3", "monster", "kamacho", "vagrant", "outlaw"}},
    {"FMMC_VHL_9", {"bati", "akuma", "double", "hakuchou", "sanchez", "ruffian", "pcj", "nemesis", "carbonrs", "bf400", "cliffhanger", "vader", "daemon", "gargoyle", "shinobi", "reever"}},
    {"FMMC_VHL_10", {"bmx", "scorcher", "tribike", "tribike2", "cruiser", "fixter"}},
    {"FMMC_VHL_18", {"buzzard2", "frogger", "maverick", "swift", "volatus", "supervolito", "havok"}}, {"FMMC_VHL_19", {"stunt", "besra", "duster", "mammatus", "velum", "vestra", "cuban800", "dodo", "howard", "alphaz1"}},
    {"FMMC_VHL_21", {"jetmax", "speeder", "squalo", "suntrap", "tropic", "toro", "dinghy", "seashark"}}, {"FMMC_VHL_26", {"formula", "formula2", "openwheel1", "openwheel2"}},
    {"FMMC_VHL_28", {"veto", "veto2"}}, {"FMMC_VHL_24", {"dune3", "tampa3", "insurgent3", "technical3", "apc", "halftrack"}}, {"FMMC_VHL_23", {"voltic2", "ruiner2", "blazer5", "scramjet", "vigilante", "oppressor", "deluxo", "stromberg", "toreador"}}};
static const int NJC_CLASSES = (int)(sizeof JC_CLASSES / sizeof *JC_CLASSES);
struct JcCp { Vec3 p{}; RaceCpExt e; std::string tf; };
struct JcState {
    bool on = false, testing = false, tested = false, changed = false;
    int kind = JK_RACE; std::string id;
    JobMap m;                                  // title, description, area, start points, enemies, weapons, props and options (a race's too)
    std::vector<JcCp> cps; bool laps = true; int defLaps = 3, cls = 4, veh = 0;
    std::vector<int> objs, blips, marks;       // the props standing, in the props' order
    Vec3 cam{}, hit{}, back{}; float yaw = 0.f, pitch = -35.f, backH = 0.f; int camId = 0, hitEnt = 0; bool hitOk = false;
    float rot = 0.f, height = 0.f, px = 0.f, py = 0.f; bool snap = true, snapped = false;   // the thing in your hands
    int cat = 0, item = 0, tint = 0, weapon = 0, cpSize = 1, cpKind = 0, cpTf = -1, insert = -1;
    int ghost = 0; uint32_t ghostModel = 0; Vec3 gp{}, gr{}; int hover = -1; int from = 0;
};
static JcState g_jc;
static bool CreatorOn() { return g_jc.on; }
static bool JcBack(const Frame &);
static std::string JcDir() { return g_dir + "GoriOnline\\Creator\\"; }
static std::string JcText(const char *label, const char *ours) { std::string t = Label(label); return t.empty() || t == "NULL" ? ours : t; }
static bool JcPage(int id) { return g_menuOpen && !g_stack.empty() && (int)g_stack.back().id == id; }
static void JcChanged() { g_jc.changed = true; g_jc.tested = false; }

// ---- files
static std::string JcVecs(const Vec3 &p) { char b[96]; std::snprintf(b, sizeof b, "<X>%.3f</X><Y>%.3f</Y><Z>%.3f</Z>", p.x, p.y, p.z); return b; }
static std::string JcClean(std::string s, size_t max) { std::string o; for (char c : s) if ((unsigned char)c >= 32 && c != '<' && c != '>' && c != '&' && c != '|' && c != '~') o += c; return o.substr(0, max); }
static std::string JcMe() { if (g_myName.empty() && LO().getPlayerName) { char b[64] = {0}; LO().getPlayerName(b, sizeof b); g_myName = b; } return g_myName.empty() ? "You" : g_myName; }
static std::vector<std::string> JcModels() {   // the race's vehicles: the default one first
    std::vector<std::string> v; const JcClass &c = JC_CLASSES[g_jc.cls];
    for (const char *m : c.models) if (NB(N<int>(N_IS_MODEL_IN_CDIMAGE, Joaat(m)))) v.push_back(m);
    if (v.empty()) v.push_back("elegy2");
    g_jc.veh = std::clamp(g_jc.veh, 0, (int)v.size() - 1);
    std::rotate(v.begin(), v.begin() + g_jc.veh, v.begin() + g_jc.veh + 1);
    return v;
}
static std::string JcXml() {
    const JcState &j = g_jc; const JobMap &m = j.m;
    std::string x = "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n", root = JC_KIND[j.kind];
    x += "<" + root + ">\n<Name>" + m.name + "</Name>\n<Description>" + m.desc + "</Description>\n<Author>" + JcMe() + "</Author>\n";
    if (j.kind == JK_RACE) {
        x += "<Checkpoints>\n"; for (auto &c : j.cps) x += "<Vector3>" + JcVecs(c.p) + "</Vector3>\n"; x += "</Checkpoints>\n<CheckpointData>\n";
        for (auto &c : j.cps) {
            x += "<Cp><Size>" + XmlNum(c.e.size) + "</Size><Kind>" + (c.e.air ? "air" : "ground") + "</Kind>";
            if (c.e.split) x += "<Split>" + JcVecs(c.e.sp) + "<Size>" + XmlNum(c.e.spSize) + "</Size><Kind>" + (c.e.spAir ? "air" : "ground") + "</Kind></Split>";
            x += "</Cp>\n";
        }
        x += "</CheckpointData>\n<SpawnPoints>\n"; for (auto &g : m.spawns) x += "<SpawnPoint><Position>" + JcVecs(g.first) + "</Position><Heading>" + XmlNum(g.second) + "</Heading></SpawnPoint>\n";
        x += "</SpawnPoints>\n<AvailableVehicles>\n"; for (auto &v : JcModels()) x += "<VehicleHash>" + v + "</VehicleHash>\n";
        x += "</AvailableVehicles>\n<VehicleClass>" + std::to_string(j.cls) + "</VehicleClass>\n<LapsAvailable>" + (j.laps ? "true" : "false") + "</LapsAvailable>\n<Laps>" + std::to_string(j.defLaps) + "</Laps>\n<Transforms>\n";
        for (size_t i = 0; i < j.cps.size(); ++i) if (!j.cps[i].tf.empty()) x += "<Transform><Checkpoint>" + std::to_string(i) + "</Checkpoint><VehicleHash>" + j.cps[i].tf + "</VehicleHash></Transform>\n";
        x += "</Transforms>\n"; if (!m.spawns.empty()) x += "<Trigger>" + JcVecs(m.spawns[0].first) + "</Trigger>\n";
    } else {
        x += "<Area>" + JcVecs(V3(m.at.x, m.at.y, m.at.z)) + "</Area>\n<Radius>" + XmlNum(m.at.r) + "</Radius>\n<SpawnPoints>\n";
        for (auto &g : m.spawns) x += "<SpawnPoint><Position>" + JcVecs(g.first) + "</Position><Heading>" + XmlNum(g.second) + "</Heading></SpawnPoint>\n";
        x += "</SpawnPoints>\n<EnemyPoints>\n"; for (auto &e : m.enemies) x += "<Vector3>" + JcVecs(e) + "</Vector3>\n";
        x += "</EnemyPoints>\n<Weapons>\n"; for (auto &w : m.weapons) { char b[96]; std::snprintf(b, sizeof b, ",%.3f,%.3f,%.3f", w.second.x, w.second.y, w.second.z); x += std::string("<W>") + JOB_WEAPONS[w.first].pickup + b + "</W>\n"; }
        x += "</Weapons>\n<Minutes>" + std::to_string(m.minutes) + "</Minutes>\n<Loadout>" + std::to_string(m.loadout) + "</Loadout>\n<Enemies>" + std::to_string(m.gang) + "</Enemies>\n<Vehicles>" + (m.cars ? "1" : "0") +
             "</Vehicles>\n<Helicopters>" + (m.helis ? "1" : "0") + "</Helicopters>\n";
    }
    x += "<Tod>" + std::to_string(m.tod) + "</Tod>\n<Weather>" + std::to_string(m.weather) + "</Weather>\n<Props>\n";
    for (auto &p : m.props) { char b[160]; std::snprintf(b, sizeof b, "<P>%.3f,%.3f,%.3f,%.2f,%.2f,%.2f,%d,%d,%d</P>\n", p.pos.x, p.pos.y, p.pos.z, p.rot.x, p.rot.y, p.rot.z, (int32_t)p.hash, p.dyn ? 1 : 0, p.tex); x += b; }
    return x + "</Props>\n</" + root + ">\n";
}
static bool JcWrite() {
    CreateDirectoryA((g_dir + "GoriOnline").c_str(), nullptr); CreateDirectoryA(JcDir().c_str(), nullptr);
    return WriteUtf8File(JcDir() + g_jc.id + ".xml", JcXml());
}
static bool JcRead(const std::string &id, JcState &j) {
    std::string s, path = JcDir() + id + ".xml";
    if (!ReadUtf8File(path, s)) return false;
    j = JcState(); j.id = id; j.kind = s.find("<Survival>") != std::string::npos ? JK_SV : s.find("<Deathmatch>") != std::string::npos ? JK_DM : JK_RACE;
    if (j.kind != JK_RACE) return LoadJobMap(path, j.m);
    RaceDef d; LoadRaceFile("..\\Creator\\" + id + ".xml", d, true);   // (false for one without checkpoints yet: what it has is there all the same)
    j.m.name = d.name; j.m.desc = d.desc; j.m.spawns = d.grid; j.m.props = d.props; j.m.tod = d.tod; j.m.weather = d.weather; j.laps = d.laps; j.defLaps = std::clamp(d.defLaps, 1, 10);
    for (size_t i = 0; i < d.cps.size(); ++i) { JcCp c; c.p = d.cps[i]; if (i < d.ext.size()) c.e = d.ext[i]; auto t = d.transforms.find((int)i); if (t != d.transforms.end()) c.tf = t->second; j.cps.push_back(c); }
    j.cls = std::clamp(std::atoi(XmlInner(s, "VehicleClass").c_str()), 0, NJC_CLASSES - 1);
    int k = 0; for (const char *m : JC_CLASSES[j.cls].models) { if (!NB(N<int>(N_IS_MODEL_IN_CDIMAGE, Joaat(m)))) continue; if (!d.vehicles.empty() && d.vehicles[0] == m) j.veh = k; ++k; }
    return true;
}

// ---- what stands on the map while you create
static int JcStand(const RaceProp &p) {
    if (!LoadModel(p.hash)) return 0;
    int o = N<int>(N_CREATE_OBJECT_NO_OFFSET, p.hash, p.pos.x, p.pos.y, p.pos.z, 0, 1, 0);
    if (!o) return 0;
    N(N_SET_ENTITY_ROTATION, o, p.rot.x, p.rot.y, p.rot.z, 2, 1); N(N_FREEZE_ENTITY_POSITION, o, 1); N(N_SET_ENTITY_LOD_DIST, o, 3000);
    if (p.tex >= 0) N(N_SET_OBJECT_TINT_INDEX, o, p.tex);
    N(N_SET_MODEL_AS_NO_LONGER_NEEDED, p.hash);
    return o;
}
static void JcGhostOff() { if (g_jc.ghost) DeleteEntity(g_jc.ghost); g_jc.ghost = 0; g_jc.ghostModel = 0; }
static void JcMarks() {   // the checkpoints' cylinders and rings, and everything on the map
    JcState &j = g_jc;
    for (int m : j.marks) N(N_DELETE_CHECKPOINT, m);
    for (int &b : j.blips) RemoveBlip(b);
    j.marks.clear(); j.blips.clear();
    if (!j.on || j.testing) return;
    for (size_t i = 0; i < j.cps.size(); ++i) {
        const JcCp &c = j.cps[i]; Vec3 nx = i + 1 < j.cps.size() ? j.cps[i + 1].p : j.laps && j.cps.size() > 1 ? j.cps[0].p : c.p;
        bool last = i + 1 == j.cps.size(), tf = !c.tf.empty(); int r = tf ? 180 : 254, g = tf ? 110 : 235, b = tf ? 255 : 169;
        j.marks.push_back(RaceMarker(c.p, nx, last, c.e.air, c.e.size, r, g, b));
        if (c.e.split) j.marks.push_back(RaceMarker(c.e.sp, nx, last, c.e.spAir, c.e.spSize, r, g, b));
        int bl = CoordBlip(c.p, last ? 38 : 1, tf ? 27 : 5, "Checkpoint", false); N(N_SET_BLIP_SCALE, bl, 0.8f); if (!last && i < 99) N(N_SHOW_NUMBER_ON_BLIP, bl, (int)i + 1);
        j.blips.push_back(bl);
    }
    if (j.kind == JK_RACE) { if (!j.m.spawns.empty()) j.blips.push_back(CoordBlip(j.m.spawns[0].first, 315, 0, "Starting Grid", false)); return; }
    if (j.m.at.x != 0.f) { int b = N<int>(N_ADD_BLIP_FOR_RADIUS, j.m.at.x, j.m.at.y, j.m.at.z, j.m.at.r); N(N_SET_BLIP_COLOUR, b, 5); N(N_SET_BLIP_ALPHA, b, 90); g_jobBlips.insert(b); j.blips.push_back(b); }
    for (auto &s : j.m.spawns) { int b = CoordBlip(s.first, 1, 3, "Start Point", false); N(N_SET_BLIP_SCALE, b, 0.6f); j.blips.push_back(b); }
    for (auto &e : j.m.enemies) { int b = CoordBlip(e, 1, 1, "Enemy Spawn Point", false); N(N_SET_BLIP_SCALE, b, 0.6f); j.blips.push_back(b); }
    for (auto &w : j.m.weapons) { int b = CoordBlip(w.second, JOB_WEAPONS[w.first].blip, 0, JOB_WEAPONS[w.first].name, false); N(N_SET_BLIP_SCALE, b, 0.7f); j.blips.push_back(b); }
}
static void JcDown() { N(N_FREEZE_ENTITY_POSITION, Me(), 0); N(N_SET_ENTITY_INVINCIBLE, Me(), 0, 0); }
static void JcShow(bool on) {   // the camera, the props and the markers: up while creating, away for a test
    JcState &j = g_jc; int me = Me();
    if (on) {
        if (!j.camId) j.camId = N<int>(N_CREATE_CAM, "DEFAULT_SCRIPTED_CAMERA", 1);
        N(N_SET_CAM_COORD, j.camId, j.cam.x, j.cam.y, j.cam.z); N(N_SET_CAM_ROT, j.camId, j.pitch, 0.f, j.yaw, 2); N(N_SET_CAM_FOV, j.camId, 55.f);
        N(N_SET_CAM_ACTIVE, j.camId, 1); N(N_RENDER_SCRIPT_CAMS, 1, 0, 0, 1, 0, 0);
        N(N_SET_ENTITY_VISIBLE, me, 0, 0); N(N_SET_ENTITY_COLLISION, me, 0, 0); N(N_FREEZE_ENTITY_POSITION, me, 1); N(N_SET_ENTITY_INVINCIBLE, me, 1, 0);
        N(N_SET_ENTITY_COORDS_NO_OFFSET, me, j.cam.x, j.cam.y, j.cam.z, 0, 0, 0);
        int made = 0;
        for (const RaceProp &p : j.m.props) { j.objs.push_back(JcStand(p)); if (++made % 20 == 0) Wait(0); }
        g_menuBackHook = JcBack;
    } else {
        JcGhostOff();
        for (int &o : j.objs) if (o) DeleteEntity(o);
        j.objs.clear();
        N(N_RENDER_SCRIPT_CAMS, 0, 0, 0, 1, 0, 0); if (j.camId) N(N_DESTROY_CAM, j.camId, 0); j.camId = 0;
        N(N_SET_ENTITY_VISIBLE, me, 1, 0); N(N_SET_ENTITY_COLLISION, me, 1, 0);   // still held up there: JcDown once you are somewhere (you fell to your death from the camera's height)
        g_menuBackHook = nullptr; CloseMenu();
    }
}
static void JcStart(JcState j) {
    if (g_jc.on) return;
    if (g_mActive || InActivity()) { Notify("~r~Finish your current job first."); return; }
    CloseMenu();
    int me = Me(), v = InAnyVehicle() ? MyVehicle() : 0;
    j.back = Pos(v ? v : me); j.backH = N<float>(N_GET_ENTITY_HEADING, v ? v : me);
    N(N_DO_SCREEN_FADE_OUT, 400); Wait(450);
    if (v) { N(N_SET_ENTITY_COORDS, me, j.back.x, j.back.y, j.back.z + 1.f, 0, 0, 0, 0); Wait(50); }
    Vec3 at = !j.cps.empty() ? j.cps[0].p : !j.m.spawns.empty() ? j.m.spawns[0].first : j.m.at.x != 0.f ? V3(j.m.at.x, j.m.at.y, j.m.at.z) : j.back;
    j.yaw = j.backH; j.pitch = -35.f; float r = j.yaw / 57.2958f;
    j.cam = V3(at.x + std::sin(r) * 22.f, at.y - std::cos(r) * 22.f, at.z + 18.f);
    if (j.id.empty()) { char b[40]; std::snprintf(b, sizeof b, "%c%llx%02x", "rds"[j.kind], (unsigned long long)std::time(nullptr), Rand(256)); j.id = b; }
    if (j.m.name.empty()) j.m.name = std::string("My ") + JC_KIND[j.kind];
    j.on = true; g_jc = j;
    N(N_SET_ENTITY_COORDS_NO_OFFSET, me, j.cam.x, j.cam.y, j.cam.z, 0, 0, 0); N(N_REQUEST_COLLISION_AT_COORD, at.x, at.y, at.z);
    JcShow(true); JcMarks();
    for (int i = 0; i < 40 && !NB(N<int>(N_HAS_COLLISION_LOADED_AROUND_ENTITY, me)); ++i) Wait(50);
    N(N_DO_SCREEN_FADE_IN, 500);
    Log("creator: %s \"%s\" (%s), %d props, %d checkpoints", JC_KIND[j.kind], j.m.name.c_str(), j.id.c_str(), (int)j.m.props.size(), (int)j.cps.size());
}
static void JcExit() {
    N(N_DO_SCREEN_FADE_OUT, 400); Wait(450);
    JcShow(false); g_jc.on = false; JcMarks();
    N(N_SET_POLICE_IGNORE_PLAYER, Player(), 0);
    Vec3 b = g_jc.back; float h = g_jc.backH; g_jc = JcState();
    Teleport(b.x, b.y, b.z, h); JcDown();
    N(N_DO_SCREEN_FADE_IN, 500);
    Log("creator: out");
}

// ---- test, save, publish
static std::string JcMissing() {
    const JcState &j = g_jc;
    if (j.kind == JK_RACE) { if (j.m.spawns.empty()) return "Place the starting grid first."; if (j.cps.size() < 2) return "Place at least 2 checkpoints first."; return ""; }
    if (j.m.at.x == 0.f) return "Place the play area first.";
    if (j.m.spawns.size() < (j.kind == JK_DM ? 8u : 4u)) return j.kind == JK_DM ? "Place at least 8 start points first." : "Place at least 4 start points first.";
    if (j.kind == JK_SV && j.m.enemies.size() < 4) return "Place at least 4 enemy spawn points first.";
    return "";
}
static void JcSave(bool say) {
    if (!JcWrite()) { Notify("~r~Your " + std::string(JC_KIND[g_jc.kind]) + " could not be saved."); return; }
    g_jc.changed = false;
    if (say) Notify("~b~" + JcText("FMMC_ENDPUBS", "Saved") + "~s~~n~" + JcText(JC_YOUR[g_jc.kind], JC_KIND[g_jc.kind]) + " '" + g_jc.m.name + "' has been saved.");
    Log("creator: saved %s", g_jc.id.c_str());
}
static void JcTest() {
    std::string no = JcMissing(); if (!no.empty()) { Notify("~r~" + no); return; }
    bool was = g_jc.tested; JcSave(false);
    N(N_DO_SCREEN_FADE_OUT, 300); Wait(350);
    JcShow(false); g_jc.testing = true; JcMarks();
    g_jobTest = true; g_jobTestOk = false; g_jc.tested = was; g_jc.from = Now();
    N(N_DO_SCREEN_FADE_IN, 300);
    if (g_jc.kind == JK_RACE) { g_raceNextOpts = RaceOpts(); g_raceNextOpts.tod = g_jc.m.tod; g_raceNextOpts.weather = g_jc.m.weather; RaceStartSolo("..\\Creator\\" + g_jc.id + ".xml", 1, JcModels()[0]); JcDown(); return; }
    JobMap m = g_jc.m; m.id = JOB_TEST_ID; m.sv = g_jc.kind == JK_SV; m.author = JcMe(); g_jobMaps[JOB_TEST_ID] = m;
    if (g_jc.kind == JK_SV) { SvHost(JOB_TEST_ID, true); N(N_SET_ENTITY_INVINCIBLE, Me(), 0, 0); return; }
    g_dm = DmRun(); g_dm.arena = JOB_TEST_ID; g_dm.minutes = m.minutes; g_dm.loadout = m.loadout; DmBegin(4000); N(N_SET_ENTITY_INVINCIBLE, Me(), 0, 0);
}
static bool JcPlaying() { return g_race.phase != RP_NONE || g_dm.phase != DP_NONE || g_sv.phase != SVP_NONE; }
static void JcTestOver() {
    JcState &j = g_jc;
    if (j.kind == JK_DM && Now() - j.from > 20000) g_jobTestOk = true;   // nobody to fight: having been in it is enough
    if (g_jobTestOk) j.tested = true;
    g_jobTest = false; j.testing = false;
    N(N_DO_SCREEN_FADE_OUT, 200); Wait(250);
    JcShow(true); JcMarks(); N(N_DO_SCREEN_FADE_IN, 400);
    Notify(j.tested ? "Your " + std::string(JC_KIND[j.kind]) + " has been tested: it can be published." : "Complete a test of your " + std::string(JC_KIND[j.kind]) + " to be able to publish it.");
    Log("creator: test over, %s", j.tested ? "ok" : "not completed");
}
static bool JcServer(const std::string &id, const char *doing, std::string &why) {   // wait for the server's word
    char b[256];
    for (int t0 = Now(); Now() - t0 < 15000;) {
        N(N_DISABLE_ALL_CONTROL_ACTIONS, 0); Spinner(doing);
        b[0] = 0; LO().creationResult(b, sizeof b);
        auto f = Split(b, '|');
        if (f.size() >= 2 && f[1] == id) { why = f.size() > 2 ? f[2] : ""; return f[0] == "1"; }
        Wait(0);
    }
    why = "The server did not answer."; return false;
}
static void JcPublish() {
    std::string no = JcMissing();
    if (no.empty() && !LO().publishCreation) no = "Publishing needs GTA Local Online.";
    if (no.empty() && !g_jc.tested) no = "Test your " + std::string(JC_KIND[g_jc.kind]) + " before publishing it.";
    std::string x = JcXml();
    if (no.empty() && x.size() > 56 * 1024) no = "Your " + std::string(JC_KIND[g_jc.kind]) + " is too big to publish: remove some props.";
    if (!no.empty()) { Notify("~r~" + no); return; }
    if (!CoronaAsk("", ("Are you sure you want to publish " + JcText(JC_YOUR[g_jc.kind], JC_KIND[g_jc.kind]) + " '" + g_jc.m.name + "'?").c_str())) return;
    JcSave(false);
    std::string why; { char b[256]; LO().creationResult(b, sizeof b); }   // an older answer
    if (!LO().publishCreation(g_jc.id.c_str(), JC_KINDID[g_jc.kind], g_jc.m.name.c_str(), x.c_str())) { Notify("~r~You are not connected to the server."); return; }
    if (JcServer(g_jc.id, JcText("FMMC_ENDPBWT", "Publishing").c_str(), why)) {
        Sound("Mission_Pass_Notify", "DLC_HEISTS_GENERAL_FRONTEND_SOUNDS");
        Shard("~y~PUBLISHED", g_jc.m.name + " is now available to every player.");
        g_raceListAt = g_jobMapsAt = g_wjobsAt = -100000; g_wjobReset = true;
        Log("creator: published %s (%d bytes)", g_jc.id.c_str(), (int)x.size());
    } else { Notify("~r~" + (why.empty() ? std::string("Your job could not be published.") : why)); Log("creator: not published: %s", why.c_str()); }
}
static bool JcAsk(const char *label, const std::string &now, int max, std::string &out) {   // the game's own keyboard
    std::string a = now.substr(0, 60), b = now.size() > 60 ? now.substr(60, 60) : "", c = now.size() > 120 ? now.substr(120, 60) : "";
    N(N_DISPLAY_ONSCREEN_KEYBOARD, 0, label, "", a.c_str(), b.c_str(), c.c_str(), "", max);
    int st;
    while (!(st = N<int>(N_UPDATE_ONSCREEN_KEYBOARD))) { N(N_DISABLE_ALL_CONTROL_ACTIONS, 0); Wait(0); }
    g_noPauseUntil = Now() + 1200;
    if (st != 1) return false;
    const char *r = N<const char *>(N_GET_ONSCREEN_KEYBOARD_RESULT); out = JcClean(r ? r : "", (size_t)max);
    return !out.empty();
}

// ---- the camera and the crosshair
static void JcCamera() {
    JcState &j = g_jc;
    bool key = NB(N<int>(N_IS_USING_KEYBOARD_AND_MOUSE, 2));
    float dt = std::min(0.1f, N<float>(N_GET_FRAME_TIME));
    auto ax = [](int c) { float v = N<float>(N_GET_DISABLED_CONTROL_NORMAL, 0, c); return std::fabs(v) < 0.08f ? 0.f : v; };
    auto held = [](int c) { return NB(N<int>(N_IS_DISABLED_CONTROL_PRESSED, 0, c)); };
    float lx = ax(30), ly = ax(31), rx = key ? N<float>(N_GET_DISABLED_CONTROL_NORMAL, 0, 1) : ax(1), ry = key ? N<float>(N_GET_DISABLED_CONTROL_NORMAL, 0, 2) : ax(2);
    j.yaw -= key ? rx * 8.f : rx * 110.f * dt; j.pitch = std::clamp(j.pitch - (key ? ry * 8.f : ry * 80.f * dt), -89.f, 60.f);
    if (j.yaw > 180.f) j.yaw -= 360.f; if (j.yaw < -180.f) j.yaw += 360.f;
    float up = key ? (held(38) || held(51) ? 1.f : 0.f) - (held(44) ? 1.f : 0.f) : ax(24) - ax(25);
    float turn = key ? (held(25) ? 1.f : 0.f) - (held(24) ? 1.f : 0.f) : (held(37) ? 1.f : 0.f) - (held(44) ? 1.f : 0.f);   // pad: LB / RB
    j.rot = std::fmod(j.rot + turn * 75.f * dt + 360.f, 360.f);
    float far_ = j.hitOk ? Dist(j.cam, j.hit) : 80.f, sp = std::clamp(far_ * 1.1f, 10.f, 160.f) * (key && held(21) ? 3.f : 1.f) * dt, a = j.yaw / 57.2958f;
    j.cam.x += (std::cos(a) * lx + std::sin(a) * ly) * sp; j.cam.y += (std::sin(a) * lx - std::cos(a) * ly) * sp; j.cam.z += up * sp;
    float gz = GroundAt(j.cam.x, j.cam.y, j.cam.z + 2.f, -200.f);
    j.cam.z = std::clamp(j.cam.z, gz > -190.f ? gz + 1.f : -20.f, 2200.f); j.cam.x = std::clamp(j.cam.x, -8000.f, 8000.f); j.cam.y = std::clamp(j.cam.y, -8000.f, 9000.f);
    N(N_SET_CAM_COORD, j.camId, j.cam.x, j.cam.y, j.cam.z); N(N_SET_CAM_ROT, j.camId, j.pitch, 0.f, j.yaw, 2);
    N(N_SET_ENTITY_COORDS_NO_OFFSET, Me(), j.cam.x, j.cam.y, j.cam.z, 0, 0, 0); N(N_SET_ENTITY_VISIBLE, Me(), 0, 0);
    // what the crosshair points at
    float p = j.pitch / 57.2958f; Vec3 d = V3(-std::sin(a) * std::cos(p), std::cos(a) * std::cos(p), std::sin(p)), to = V3(j.cam.x + d.x * 400.f, j.cam.y + d.y * 400.f, j.cam.z + d.z * 400.f);
    int h = N<int>(N_START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE, j.cam.x, j.cam.y, j.cam.z, to.x, to.y, to.z, 1 | 16, j.ghost ? j.ghost : Me(), 7), got = 0, ent = 0; Vec3 end{}, nrm{};
    N<int>(N_GET_SHAPE_TEST_RESULT, h, &got, &end, &nrm, &ent);
    j.hitOk = (got & 0xff) != 0; j.hitEnt = j.hitOk ? ent : 0;
    j.hit = j.hitOk ? end : V3(j.cam.x + d.x * 45.f, j.cam.y + d.y * 45.f, j.cam.z + d.z * 45.f);
}
// ---- the prop in your hands: at the crosshair, or snapped to the end of the piece next to it (tracks, tubes, walls)
static const CrProp &JcProp() { const CrCat &c = CR_CATS[g_jc.cat]; return CR_PROPS[c.first + g_jc.item]; }
static bool JcDynamic() { return !std::strcmp(CR_CATS[g_jc.cat].label, "FMMC_PLIB_13D"); }
static std::string JcPropName(int i) { std::string t = *CR_PROPS[i].label ? Label(CR_PROPS[i].label) : ""; return t.empty() || t == "NULL" ? CR_PROPS[i].model : t; }
static void JcStepProp(int d) {
    const CrCat &c = CR_CATS[g_jc.cat];
    for (int k = 0; k < c.count; ++k) { g_jc.item = (g_jc.item + d + c.count) % c.count; if (NB(N<int>(N_IS_MODEL_IN_CDIMAGE, Joaat(JcProp().model)))) break; }
    g_jc.tint = 0;
}
static bool JcFaces(uint32_t model, Vec3 f[4]) { Vec3 a{}, b{}; N(N_GET_MODEL_DIMENSIONS, model, &a, &b); float cx = (a.x + b.x) / 2, cy = (a.y + b.y) / 2; f[0] = V3(cx, b.y, 0); f[1] = V3(cx, a.y, 0); f[2] = V3(b.x, cy, 0); f[3] = V3(a.x, cy, 0); return b.x - a.x > 3.f || b.y - a.y > 3.f; }
static void JcGhost() {
    JcState &j = g_jc;
    if (!JcPage(JM_PROPS) || j.hover >= 0) { if (j.ghost) N(N_SET_ENTITY_VISIBLE, j.ghost, 0, 0); if (!JcPage(JM_PROPS)) JcGhostOff(); return; }
    uint32_t m = Joaat(JcProp().model);
    if (m != j.ghostModel) {
        JcGhostOff();
        if (!NB(N<int>(N_IS_MODEL_IN_CDIMAGE, m))) return;
        N(N_REQUEST_MODEL, m); if (!NB(N<int>(N_HAS_MODEL_LOADED, m))) return;
        j.ghost = N<int>(N_CREATE_OBJECT_NO_OFFSET, m, j.hit.x, j.hit.y, j.hit.z, 0, 1, 0); if (!j.ghost) return;
        j.ghostModel = m; N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m); N(N_FREEZE_ENTITY_POSITION, j.ghost, 1); N(N_SET_ENTITY_COLLISION, j.ghost, 0, 0); N(N_SET_ENTITY_ALPHA, j.ghost, 170, 0);
    }
    N(N_SET_ENTITY_VISIBLE, j.ghost, 1, 0); N(N_SET_OBJECT_TINT_INDEX, j.ghost, j.tint);
    Vec3 lo{}, hi{}; N(N_GET_MODEL_DIMENSIONS, m, &lo, &hi);
    j.gr = V3(j.px, j.py, j.rot); j.gp = V3(j.hit.x, j.hit.y, j.hit.z - lo.z + j.height); j.snapped = false;
    Vec3 mine[4], its[4];
    if (j.snap && !JcDynamic() && JcFaces(m, mine)) {
        int best = -1, bf = 0; float bd = 14.f;
        for (size_t i = 0; i < j.objs.size(); ++i) {
            if (!j.objs[i] || Dist(j.m.props[i].pos, j.hit) > 120.f || !JcFaces(j.m.props[i].hash, its)) continue;
            for (int k = 0; k < 4; ++k) { float d = Dist(N<Vec3>(N_GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS, j.objs[i], its[k].x, its[k].y, 0.f), j.hit); if (d < bd) { bd = d; best = (int)i; bf = k; } }
        }
        if (best >= 0) {
            const RaceProp &t = j.m.props[best]; int o = j.objs[best]; JcFaces(t.hash, its);
            Vec3 e = N<Vec3>(N_GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS, o, its[bf].x, its[bf].y, 0.f), c = N<Vec3>(N_GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS, o, (its[0].x), (its[2].y), 0.f), outw = V3(e.x - c.x, e.y - c.y, e.z - c.z);
            float rel = j.rot - t.rot.z; rel = std::round(rel / 90.f) * 90.f;
            j.gr = std::fabs(rel) < 1.f || std::fabs(std::fabs(rel) - 360.f) < 1.f ? V3(t.rot.x + j.px, t.rot.y + j.py, t.rot.z) : V3(j.px, j.py, t.rot.z + rel);
            N(N_SET_ENTITY_COORDS_NO_OFFSET, j.ghost, t.pos.x, t.pos.y, t.pos.z, 0, 0, 0); N(N_SET_ENTITY_ROTATION, j.ghost, j.gr.x, j.gr.y, j.gr.z, 2, 1);
            Vec3 pick{}; float bw = 1e9f;
            for (auto &f : mine) { Vec3 w = N<Vec3>(N_GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS, j.ghost, f.x, f.y, 0.f); w = V3(w.x - t.pos.x, w.y - t.pos.y, w.z - t.pos.z); float dot = w.x * outw.x + w.y * outw.y + w.z * outw.z; if (dot < bw) { bw = dot; pick = w; } }
            j.gp = V3(e.x - pick.x, e.y - pick.y, e.z - pick.z + j.height); j.snapped = true;
        }
    }
    N(N_SET_ENTITY_COORDS_NO_OFFSET, j.ghost, j.gp.x, j.gp.y, j.gp.z, 0, 0, 0); N(N_SET_ENTITY_ROTATION, j.ghost, j.gr.x, j.gr.y, j.gr.z, 2, 1);
}
// ---- place, pick up, delete
static int JcNear() {   // the thing of this page under the crosshair
    JcState &j = g_jc; float bd = 3.5f; int best = -1; int page = g_stack.empty() ? 0 : (int)g_stack.back().id;
    auto look = [&](const Vec3 &p, int i, float r) { float d = std::hypot(p.x - j.hit.x, p.y - j.hit.y); if (std::fabs(p.z - j.hit.z) < 12.f && d < r && d < bd) { bd = d; best = i; } };
    if (page == JM_PROPS && j.hitEnt) { for (size_t i = 0; i < j.objs.size(); ++i) if (j.objs[i] == j.hitEnt) { return j.snap && j.insert != -2 && !NB(N<int>(N_IS_DISABLED_CONTROL_PRESSED, 0, 36)) && !JcDynamic() && j.snapped ? -1 : (int)i; } }
    if (page == JM_CPS) for (size_t i = 0; i < j.cps.size(); ++i) { look(j.cps[i].p, (int)i, 3.5f); if (j.cps[i].e.split) look(j.cps[i].e.sp, (int)i, 3.5f); }
    if (page == JM_SPAWNS) for (size_t i = 0; i < j.m.spawns.size(); ++i) look(j.m.spawns[i].first, (int)i, 1.6f);
    if (page == JM_ENEMIES) for (size_t i = 0; i < j.m.enemies.size(); ++i) look(j.m.enemies[i], (int)i, 1.6f);
    if (page == JM_WEAPONS) for (size_t i = 0; i < j.m.weapons.size(); ++i) look(j.m.weapons[i].second, (int)i, 1.6f);
    return best;
}
static void JcSetGrid(const Vec3 &p, float h) {   // 8 places, two columns, the first one here
    JcState &j = g_jc; j.m.spawns.clear(); float a = h / 57.2958f; const JcClass &c = JC_CLASSES[j.cls]; bool wide = !std::strcmp(c.name, "FMMC_VHL_18") || !std::strcmp(c.name, "FMMC_VHL_19") || !std::strcmp(c.name, "FMMC_VHL_21");
    float gap = wide ? 9.f : 2.3f, row = wide ? 20.f : 7.5f;
    for (int i = 0; i < 8; ++i) {
        float sx = i % 2 ? gap : -gap, sy = -row * (i / 2); Vec3 q = V3(p.x + std::cos(a) * sx - std::sin(a) * sy, p.y + std::sin(a) * sx + std::cos(a) * sy, p.z);
        float g = GroundAt(q.x, q.y, p.z + 3.f, -500.f); if (g > p.z - 4.f) q.z = g; q.z += 0.3f;
        j.m.spawns.push_back({q, h});
    }
}
static void JcPlace() {
    JcState &j = g_jc; int page = (int)g_stack.back().id; Vec3 p = j.hit; p.z += j.height;
    auto full = [](size_t n, int max) { if ((int)n < max) return false; Notify("~r~You have placed the maximum number of these."); Sound("ERROR", "HUD_FRONTEND_DEFAULT_SOUNDSET"); return true; };
    if (page != JM_PROPS && !j.hitOk && page != JM_CPS) { Sound("ERROR", "HUD_FRONTEND_DEFAULT_SOUNDSET"); return; }
    if (page == JM_PROPS) {
        if (!j.ghost || full(j.m.props.size(), JC_MAX_PROPS)) return;
        RaceProp r; r.pos = j.gp; r.rot = j.gr; r.hash = j.ghostModel; r.dyn = JcDynamic(); r.tex = j.tint;
        int o = JcStand(r); if (!o) { Sound("ERROR", "HUD_FRONTEND_DEFAULT_SOUNDSET"); return; }
        j.m.props.push_back(r); j.objs.push_back(o);
    } else if (page == JM_CPS) {
        if (j.cpKind == 2) {   // the other route of the last one
            if (j.cps.empty()) { Notify("~r~Place a checkpoint first."); return; }
            RaceCpExt &e = j.cps.back().e; e.split = true; e.sp = p; e.spSize = 0.6f + 0.4f * j.cpSize; e.spAir = j.height > 6.f;
        } else {
            if (full(j.cps.size(), JC_MAX_CPS)) return;
            JcCp c; c.p = p; c.e.size = 0.6f + 0.4f * j.cpSize; c.e.air = j.cpKind == 1; if (j.cpTf >= 0) c.tf = TRANSFORM_VEHICLES[j.cpTf];
            if (j.insert >= 0 && j.insert <= (int)j.cps.size()) j.cps.insert(j.cps.begin() + j.insert, c); else j.cps.push_back(c);
            j.insert = -1;
        }
    } else if (page == JM_GRID) JcSetGrid(j.hit, j.rot);
    else if (page == JM_AREA) { j.m.at.x = p.x; j.m.at.y = p.y; j.m.at.z = p.z; }
    else if (page == JM_SPAWNS) { if (full(j.m.spawns.size(), JC_MAX_POINTS)) return; j.m.spawns.push_back({p, j.rot}); }
    else if (page == JM_ENEMIES) { if (full(j.m.enemies.size(), JC_MAX_POINTS)) return; j.m.enemies.push_back(p); }
    else if (page == JM_WEAPONS) { if (full(j.m.weapons.size(), JC_MAX_POINTS)) return; j.m.weapons.push_back({j.weapon, p}); }
    else return;
    Sound("CHECKPOINT_NORMAL", "HUD_MINI_GAME_SOUNDSET"); JcChanged(); JcMarks();
}
static void JcTake(int i, bool hold) {   // delete it, or pick it up to put it somewhere else
    JcState &j = g_jc; int page = (int)g_stack.back().id;
    if (i < 0) return;
    if (page == JM_PROPS) {
        RaceProp r = j.m.props[i]; if (j.objs[i]) DeleteEntity(j.objs[i]);
        j.objs.erase(j.objs.begin() + i); j.m.props.erase(j.m.props.begin() + i);
        if (hold) for (int c = 0; c < NCR_CATS; ++c) for (int k = 0; k < CR_CATS[c].count; ++k) if (Joaat(CR_PROPS[CR_CATS[c].first + k].model) == r.hash) { j.cat = c; j.item = k; c = NCR_CATS; break; }
        if (hold) { j.rot = std::fmod(r.rot.z + 360.f, 360.f); j.px = r.rot.x; j.py = r.rot.y; j.tint = std::max(0, r.tex); }
    } else if (page == JM_CPS) {
        JcCp c = j.cps[i]; j.cps.erase(j.cps.begin() + i);
        if (hold) { j.insert = i; j.cpSize = std::clamp((int)std::lround((c.e.size - 0.6f) / 0.4f), 0, 6); j.cpKind = c.e.air ? 1 : 0; j.cpTf = -1; for (int k = 0; k < NTRANSFORM_VEHICLES; ++k) if (c.tf == TRANSFORM_VEHICLES[k]) j.cpTf = k; }
    } else if (page == JM_SPAWNS) { if (hold) j.rot = std::fmod(j.m.spawns[i].second + 360.f, 360.f); j.m.spawns.erase(j.m.spawns.begin() + i); }
    else if (page == JM_ENEMIES) j.m.enemies.erase(j.m.enemies.begin() + i);
    else if (page == JM_WEAPONS) { if (hold) j.weapon = j.m.weapons[i].first; j.m.weapons.erase(j.m.weapons.begin() + i); }
    else return;
    j.hover = -1; Sound(hold ? "SELECT" : "BACK", "HUD_FRONTEND_DEFAULT_SOUNDSET"); JcChanged(); JcMarks();
}
// ---- drawing
static void JcArrow(const Vec3 &p, float h, int r, int g, int b) {   // a place that faces a way
    N(N_DRAW_MARKER, 26, p.x, p.y, p.z + 0.25f, 0.f, 0.f, 0.f, 0.f, 0.f, h, 1.6f, 1.6f, 1.6f, r, g, b, 200, 0, 0, 2, 0, (const char *)nullptr, (const char *)nullptr, 0);
}
static void JcDraw() {
    JcState &j = g_jc; int page = g_stack.empty() ? 0 : (int)g_stack.back().id;
    auto nearCam = [&](const Vec3 &p) { return Dist(p, j.cam) < 260.f; };
    for (size_t i = 0; i < j.cps.size(); ++i) if (nearCam(j.cps[i].p)) Text3D(V3(j.cps[i].p.x, j.cps[i].p.y, j.cps[i].p.z + 2.5f), std::to_string(i + 1) + (j.cps[i].tf.empty() ? "" : " > " + RaceVehLabel(j.cps[i].tf)));
    for (size_t i = 0; i < j.m.spawns.size(); ++i) if (nearCam(j.m.spawns[i].first)) JcArrow(j.m.spawns[i].first, j.m.spawns[i].second, 93, 182, 229);
    for (auto &e : j.m.enemies) if (nearCam(e)) Marker(V3(e.x, e.y, e.z + 1.f), 224, 50, 50);
    for (auto &w : j.m.weapons) if (nearCam(w.second)) { Marker(V3(w.second.x, w.second.y, w.second.z + 1.f), 240, 200, 80); Text3D(V3(w.second.x, w.second.y, w.second.z + 1.f), JOB_WEAPONS[w.first].name); }
    if (j.kind != JK_RACE && j.m.at.x != 0.f) N(N_DRAW_MARKER, 1, j.m.at.x, j.m.at.y, j.m.at.z - 12.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, j.m.at.r * 2.f, j.m.at.r * 2.f, 30.f, 240, 200, 80, 45, 0, 0, 2, 0, (const char *)nullptr, (const char *)nullptr, 0);
    // the crosshair, with what is in your hands
    bool bad = !j.hitOk && page != JM_CPS && page != JM_PROPS; int r = j.hover >= 0 ? 93 : bad ? 224 : 255, g = j.hover >= 0 ? 182 : bad ? 50 : 255, b = j.hover >= 0 ? 229 : bad ? 50 : 255;
    N(N_DRAW_MARKER, 25, j.hit.x, j.hit.y, j.hit.z + 0.06f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.5f, 1.5f, 1.5f, r, g, b, 190, 0, 0, 2, 0, (const char *)nullptr, (const char *)nullptr, 0);
    Text("+", 0.5f, 0.488f, 0.4f, 0, r, g, b, 200, 0);
    if (j.hover < 0 && (page == JM_GRID || page == JM_SPAWNS)) JcArrow(V3(j.hit.x, j.hit.y, j.hit.z + j.height), j.rot, 255, 255, 255);
    if (j.hover < 0 && page == JM_CPS) {
        float s = 0.6f + 0.4f * j.cpSize; bool air = j.cpKind == 1;
        N(N_DRAW_MARKER, air ? 6 : 1, j.hit.x, j.hit.y, j.hit.z + j.height - (air ? 0.f : 1.f), 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, (air ? 16.f : 11.f) * s, (air ? 16.f : 11.f) * s, air ? 16.f * s : 5.f, 254, 235, 169, 90, air ? 0 : 0, air ? 1 : 0, 2, 0, (const char *)nullptr, (const char *)nullptr, 0);
        if (j.height > 0.5f) N(N_DRAW_LINE, j.hit.x, j.hit.y, j.hit.z, j.hit.x, j.hit.y, j.hit.z + j.height, 254, 235, 169, 200);
    }
    if (j.hover >= 0 && page == JM_PROPS && j.hover < (int)j.objs.size() && j.objs[j.hover]) { Vec3 q = Pos(j.objs[j.hover]); N(N_DRAW_MARKER, 2, q.x, q.y, q.z + 5.f, 0.f, 0.f, 0.f, 180.f, 0.f, 0.f, 1.2f, 1.2f, 1.2f, 93, 182, 229, 220, 1, 1, 2, 0, (const char *)nullptr, (const char *)nullptr, 0); }
    int row = 0;
    RaceBar(row++, "PROPS", std::to_string(j.m.props.size()) + "/" + std::to_string(JC_MAX_PROPS));
    if (j.kind == JK_RACE) RaceBar(row++, "CHECKPOINTS", std::to_string(j.cps.size()) + "/" + std::to_string(JC_MAX_CPS));
    else { if (j.kind == JK_SV) RaceBar(row++, "ENEMY POINTS", std::to_string(j.m.enemies.size()) + "/" + std::to_string(JC_MAX_POINTS)); RaceBar(row++, "WEAPONS", std::to_string(j.m.weapons.size()) + "/" + std::to_string(JC_MAX_POINTS)); RaceBar(row++, "START POINTS", std::to_string(j.m.spawns.size()) + "/" + std::to_string(JC_MAX_POINTS)); }
}
static void CreatorTick() {
    JcState &j = g_jc;
    if (!j.on) return;
    if (j.testing) { if (JcPlaying()) { if (!g_menuOpen && Now() - j.from < 25000 && Now() - j.from > 9000) Help("To end the test, open the Interaction Menu and select Quit Job."); return; } JcTestOver(); }
    if (Dead(Me()) || !YouActive()) { JcSave(false); JcExit(); return; }
    g_ctlBusy = true; NoCops();
    if (!NB(N<int>(N_HAS_THIS_ADDITIONAL_TEXT_LOADED, "FMMC", 2))) N(N_REQUEST_ADDITIONAL_TEXT, "FMMC", 2);   // the names of the props and their categories
    N(N_HIDE_HUD_COMPONENT_THIS_FRAME, 19); N(N_HIDE_HUD_COMPONENT_THIS_FRAME, 14);
    N(N_SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME, 0.f); N(N_SET_PED_DENSITY_MULTIPLIER_THIS_FRAME, 0.f); N(N_SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME, 0.f);
    if (!g_menuOpen || g_stack.empty() || (int)g_stack[0].id != JM_ROOT) { g_menuOpen = true; g_stack.clear(); Open((MenuId)JM_ROOT); g_menuBackHook = JcBack; }
    JcCamera();
    int page = (int)g_stack.back().id; bool place = page >= JM_GRID && page <= JM_WEAPONS;
    j.hover = JcNear();
    JcGhost(); JcDraw();
    std::vector<std::pair<int, std::string>> b = {{202, "Back"}, {201, place ? "Place" : "Select"}};
    if (place && j.hover >= 0) {
        b.push_back({204, "Pick Up"}); b.push_back({203, "Delete"});
        if (PadJust(204)) JcTake(j.hover, true); else if (PadJust(203) || PadJust(214)) JcTake(j.hover, false);
    }
    Buttons(b);
}

// ---- the menu
static bool JcBack(const Frame &f) {
    if ((int)f.id == JM_ROOT) {
        if (!g_jc.changed || CoronaAsk("PM_QUIT_WARN5", "Are you sure you want to exit the Creator? Any unsaved progress will be lost.")) JcExit();
        return true;
    }
    g_jc.insert = -1; return false;
}
static void JcImport(const std::string &file) {   // a stunt track's props, all at once
    std::vector<RaceProp> props; Vec3 st{}; float h = 0.f;
    if (!LoadTrack(file, props, st, h)) { Notify("~r~This track could not be loaded."); return; }
    if ((int)(props.size() + g_jc.m.props.size()) > JC_MAX_PROPS) { Notify("~r~This track has too many props (" + std::to_string(props.size()) + ")."); return; }
    int n = 0;
    for (auto &p : props) { p.tex = -1; int o = JcStand(p); if (!o) continue; g_jc.m.props.push_back(p); g_jc.objs.push_back(o); if (++n % 20 == 0) Wait(0); }
    g_jc.cam = V3(st.x, st.y, st.z + 25.f); g_jc.yaw = h; g_jc.pitch = -30.f; JcChanged();
    Notify("Track loaded: " + std::to_string(n) + " props."); Log("creator: track %s, %d props", file.c_str(), n);
}
static bool JcMenu(const Frame &f, std::string &title, std::string &sub, std::vector<Item> &items) {
    int id = (int)f.id; if (id < JM_ROOT || id >= JM_LAST) return false;
    JcState &j = g_jc; title = j.on ? std::string(JC_KIND[j.kind]) + " Creator" : "Creator";
    auto cyc = [&](const std::string &label, const std::string &value, const std::string &help, std::function<void(int)> go, bool place = false) {
        items.push_back({label, "< " + value + " >", help, place ? std::function<void()>(JcPlace) : std::function<void()>([go] { go(1); }), nullptr, [go](int d) { go(d); }}); };
    auto wrap = [](int &v, int d, int n) { v = (v + d + n) % n; };
    auto num = [](float v, const char *u) { char b[24]; std::snprintf(b, sizeof b, "%.0f%s", v, u); return std::string(b); };
    auto places = [&] {   // the rows every placement page has
        cyc("Rotation", num(j.rot, "°"), "Also with the shoulder buttons (the mouse buttons).", [](int d) { g_jc.rot = std::fmod(g_jc.rot + 5.f * d + 360.f, 360.f); }, true); };
    auto height = [&](float step, float lo, float hi) { char b[24]; std::snprintf(b, sizeof b, "%.2f m", j.height); cyc("Height", b, "How far over what the crosshair points at.", [step, lo, hi](int d) { g_jc.height = std::clamp(g_jc.height + step * d, lo, hi); }, true); };
    auto wipe = [&](const char *what, std::function<void()> go) { items.push_back({"Delete All", "", std::string("Delete all the placed ") + what + ".", [what, go] { if (CoronaAsk("", (std::string("Delete all the placed ") + what + "?").c_str())) { go(); JcChanged(); JcMarks(); } }}); };
    switch (id) {
    case JM_ROOT: {
        sub = "MAIN MENU"; std::string no = JcMissing(), kind = JC_KIND[j.kind];
        items.push_back({kind + " Details", ">", "The title, the description and the settings of your " + kind + ".", [] { Open((MenuId)JM_DETAILS); }});
        items.push_back({"Placement", ">", "Everything you place on the map.", [] { Open((MenuId)JM_PLACE); }});
        items.push_back({(no.empty() ? "" : "~c~") + ("Test " + kind), j.tested ? "Tested" : "", no.empty() ? "Play your " + kind + " to try it. A test pays nothing." : no, [] { JcTest(); }});
        items.push_back({"Save", j.changed ? "" : "Saved", "Save your " + kind + " to carry on another time.", [] { JcSave(true); }});
        items.push_back({(no.empty() && j.tested ? "" : "~c~") + std::string("Publish"), "", !no.empty() ? no : !j.tested ? "Test your " + kind + " before publishing it." : "Make your " + kind + " available to every player.", [] { JcPublish(); }});
        items.push_back({"Exit", "", "Leave the Creator.", [] { Frame r{(MenuId)JM_ROOT, 0, 0}; JcBack(r); }});
        return true; }
    case JM_DETAILS: {
        sub = "DETAILS";
        items.push_back({"Title", j.m.name, "The name everybody will see.", [] { std::string t; if (JcAsk("FMMC_KEY_TIP8", g_jc.m.name, 25, t)) { g_jc.m.name = t; g_jc.changed = true; } }});
        items.push_back({"Description", j.m.desc.empty() ? "" : j.m.desc.substr(0, 14) + "...", j.m.desc.empty() ? "What your job is about." : j.m.desc, [] { std::string t; if (JcAsk("FMMC_KEY_TIP8", g_jc.m.desc, 120, t)) { g_jc.m.desc = t; g_jc.changed = true; } }});
        if (j.kind == JK_RACE) {
            cyc("Route Type", j.laps ? "Laps" : "Point to Point", "A circuit, or a race from one place to another.", [](int) { g_jc.laps = !g_jc.laps; JcChanged(); JcMarks(); });
            if (j.laps) cyc("Number of Laps", std::to_string(j.defLaps), "The laps the lobby starts with.", [wrap](int d) { int v = g_jc.defLaps - 1; wrap(v, d, 10); g_jc.defLaps = v + 1; g_jc.changed = true; });
            cyc("Vehicle Class", JcText(JC_CLASSES[j.cls].name, "Class"), "The class everyone races in.", [wrap](int d) { wrap(g_jc.cls, d, NJC_CLASSES); g_jc.veh = 0; JcChanged(); });
            cyc("Default Vehicle", VehName(JcModels()[0]), "The vehicle the race starts with.", [](int d) { int n = (int)JcModels().size(); g_jc.veh = (g_jc.veh + d + n) % n; g_jc.changed = true; });
        } else if (j.kind == JK_DM) {
            cyc("Time Limit", std::to_string(j.m.minutes) + " min", "", [](int d) { g_jc.m.minutes = g_jc.m.minutes + 5 * d; if (g_jc.m.minutes > 15) g_jc.m.minutes = 5; if (g_jc.m.minutes < 5) g_jc.m.minutes = 15; g_jc.changed = true; });
            cyc("Starting Weapons", DM_LOADOUT_NAMES[j.m.loadout], "What everyone is given at each spawn.", [wrap](int d) { wrap(g_jc.m.loadout, d, 3); g_jc.changed = true; });
        } else {
            static const char *G[] = {"Mixed", "The Lost MC", "Vagos", "Merryweather", "Merryweather Elite"};
            cyc("Enemies", G[j.m.gang], "Who attacks. Mixed changes them as the waves go on.", [wrap](int d) { wrap(g_jc.m.gang, d, 5); JcChanged(); });
            cyc("Enemy Vehicles", j.m.cars ? "On" : "Off", "", [](int) { g_jc.m.cars = !g_jc.m.cars; JcChanged(); });
            cyc("Enemy Helicopters", j.m.helis ? "On" : "Off", "In waves 5 and 10.", [](int) { g_jc.m.helis = !g_jc.m.helis; JcChanged(); });
        }
        cyc("Time of Day", RACE_TOD[j.m.tod], "", [wrap](int d) { wrap(g_jc.m.tod, d, 4); g_jc.changed = true; });
        cyc("Weather", RACE_WEATHER[j.m.weather], "", [wrap](int d) { wrap(g_jc.m.weather, d, 7); g_jc.changed = true; });
        return true; }
    case JM_PLACE: {
        sub = "PLACEMENT"; auto go = [&](const char *l, size_t n, const char *help, int page) { items.push_back({l, n ? std::to_string(n) + " >" : ">", help, [page] { g_jc.height = 0.f; Open((MenuId)page); }}); };
        if (j.kind == JK_RACE) { go("Starting Grid", 0, "Where the race starts and the way it faces.", JM_GRID); go("Checkpoints", j.cps.size(), "The route, in the order you place them.", JM_CPS); }
        else { go("Play Area", 0, "The zone the players have to stay in.", JM_AREA); go("Start Points", j.m.spawns.size(), "Where the players start and come back.", JM_SPAWNS);
               if (j.kind == JK_SV) go("Enemy Spawn Points", j.m.enemies.size(), "Where the enemies on foot come from.", JM_ENEMIES); go("Weapons", j.m.weapons.size(), "Weapons, health and body armor to pick up.", JM_WEAPONS); }
        go("Props", j.m.props.size(), "Ramps, tracks, walls and everything else.", JM_PROPS);
        items.push_back({"Load Stunt Track", ">", "All the props of one of the tracks in GoriOnline\\Tracks.", [] { Open((MenuId)JM_TRACKS); }});
        return true; }
    case JM_GRID: sub = "STARTING GRID"; places(); items.push_back({"Place Starting Grid", j.m.spawns.empty() ? "" : "Placed", "Eight places, the first one at the crosshair.", JcPlace}); return true;
    case JM_CPS: {
        sub = "CHECKPOINTS"; static const char *K[] = {"Ground", "Air", "Secondary"};
        cyc("Type", K[j.cpKind], j.cpKind == 2 ? "Another route: either this one or the last checkpoint you placed counts." : "Place it at the crosshair.", [wrap](int d) { wrap(g_jc.cpKind, d, 3); g_jc.height = g_jc.cpKind == 1 ? std::max(g_jc.height, 15.f) : 0.f; }, true);
        cyc("Size", std::to_string(j.cpSize + 1), "", [wrap](int d) { wrap(g_jc.cpSize, d, 7); }, true);
        height(j.cpKind == 1 ? 5.f : 0.5f, -2.f, 600.f);
        cyc("Transform", j.cpTf < 0 ? "Off" : RaceVehLabel(TRANSFORM_VEHICLES[j.cpTf]), "Passing it changes the racers' vehicle.", [](int d) { int v = g_jc.cpTf + 1, n = NTRANSFORM_VEHICLES + 1; g_jc.cpTf = (v + d + n) % n - 1; }, true);
        items.push_back({"Undo Last Checkpoint", "", "", [] { if (!g_jc.cps.empty()) { g_jc.cps.pop_back(); JcChanged(); JcMarks(); } }});
        wipe("checkpoints", [] { g_jc.cps.clear(); }); return true; }
    case JM_PROPS: {
        sub = "PROPS"; const CrCat &c = CR_CATS[j.cat];
        cyc("Category", JcText(c.label, "Props"), "Select places the prop.", [wrap](int d) { wrap(g_jc.cat, d, NCR_CATS); g_jc.item = CR_CATS[g_jc.cat].count - 1; JcStepProp(1); }, true);
        cyc("Type", JcPropName(c.first + j.item), std::to_string(j.item + 1) + " of " + std::to_string(c.count) + ".", [](int d) { JcStepProp(d); }, true);
        cyc("Color", std::to_string(j.tint + 1), "For the props that come in several colors.", [wrap](int d) { wrap(g_jc.tint, d, 16); }, true);
        places(); height(0.25f, -20.f, 300.f);
        cyc("Pitch", num(j.px, "°"), "", [](int d) { g_jc.px = std::clamp(g_jc.px + 5.f * d, -90.f, 90.f); }, true);
        cyc("Roll", num(j.py, "°"), "", [](int d) { g_jc.py = std::clamp(g_jc.py + 5.f * d, -90.f, 90.f); }, true);
        cyc("Snapping", j.snap ? "On" : "Off", "Puts the pieces end to end when the crosshair is by the end of one. Turn it off to pick up or delete a piece.", [](int) { g_jc.snap = !g_jc.snap; }, true);
        items.push_back({"Undo Last Prop", "", "", [] { if (!g_jc.m.props.empty()) { if (g_jc.objs.back()) DeleteEntity(g_jc.objs.back()); g_jc.objs.pop_back(); g_jc.m.props.pop_back(); JcChanged(); } }});
        wipe("props", [] { for (int &o : g_jc.objs) if (o) DeleteEntity(o); g_jc.objs.clear(); g_jc.m.props.clear(); }); return true; }
    case JM_AREA: sub = "PLAY AREA";
        cyc("Size", num(j.m.at.r, " m"), "The radius of the area.", [](int d) { g_jc.m.at.r = std::clamp(g_jc.m.at.r + 5.f * d, 15.f, 300.f); JcChanged(); JcMarks(); }, true);
        items.push_back({"Place Play Area", j.m.at.x != 0.f ? "Placed" : "", "Its centre goes where the crosshair points.", JcPlace}); return true;
    case JM_SPAWNS: sub = "START POINTS"; places(); items.push_back({"Place Start Point", std::to_string(j.m.spawns.size()), j.kind == JK_DM ? "At least 8." : "At least 4.", JcPlace}); wipe("start points", [] { g_jc.m.spawns.clear(); }); return true;
    case JM_ENEMIES: sub = "ENEMY SPAWN POINTS"; items.push_back({"Place Enemy Spawn Point", std::to_string(j.m.enemies.size()), "At least 4.", JcPlace}); wipe("enemy spawn points", [] { g_jc.m.enemies.clear(); }); return true;
    case JM_WEAPONS: sub = "WEAPONS"; cyc("Type", JOB_WEAPONS[j.weapon].name, "Select places it. It comes back 20 seconds after someone takes it.", [wrap](int d) { wrap(g_jc.weapon, d, NJOB_WEAPONS); }, true);
        wipe("weapons", [] { g_jc.m.weapons.clear(); }); return true;
    case JM_TRACKS: sub = "STUNT TRACKS"; g_trackList = ListUtf8(g_dir + "GoriOnline\\Tracks\\*.xml");
        for (const std::string &t : g_trackList) items.push_back({t.substr(0, t.size() - 4), "", "Adds this track's props.", [t] { JcImport(t); if (!g_stack.empty()) g_stack.pop_back(); }});
        if (items.empty()) items.push_back({"No tracks", "", "Put Map Editor .xml tracks in GoriOnline\\Tracks.", nullptr});
        return true;
    case JM_LOAD: case JM_LOADONE: break;
    }
    return true;
}
// test: jc new <0-2> | cam x y z yaw pitch | page <id> | put | set <field> <n> | take | hold | test | save | publish | exit | load <id>
static void JcCommand(const std::vector<std::string> &a) {
    const std::string c = a.size() > 1 ? a[1] : ""; auto n = [&](size_t i) { return i < a.size() ? (float)std::atof(a[i].c_str()) : 0.f; }; JcState &j = g_jc;
    if (c == "new") { JcState k; k.kind = std::clamp((int)n(2), 0, 2); JcStart(k); }
    else if (c == "load" && a.size() > 2) { JcState k; if (JcRead(a[2], k)) JcStart(k); }
    else if (!j.on) Log("jc: not creating");
    else if (c == "cam") { j.cam = V3(n(2), n(3), n(4)); j.yaw = n(5); j.pitch = n(6); }
    else if (c == "page") { g_stack.clear(); g_menuOpen = true; Open((MenuId)JM_ROOT); if (n(2) > 0) Open((MenuId)(JM_ROOT + (int)n(2))); }
    else if (c == "put") JcPlace();
    else if (c == "take") JcTake(j.hover, false);
    else if (c == "hold") JcTake(j.hover, true);
    else if (c == "test") JcTest();
    else if (c == "save") JcSave(true);
    else if (c == "publish") JcPublish();
    else if (c == "tested") j.tested = true;
    else if (c == "exit") JcExit();
    else if (c == "name") { std::string t; for (size_t i = 2; i < a.size(); ++i) t += (i > 2 ? " " : "") + a[i]; j.m.name = JcClean(t, 25); }
    else if (c == "set") { std::string k = a.size() > 2 ? a[2] : ""; float v = n(3); if (k == "rot") j.rot = v; else if (k == "h") j.height = v; else if (k == "cat") { j.cat = (int)v % NCR_CATS; j.item = 0; } else if (k == "item") j.item = (int)v % CR_CATS[j.cat].count; else if (k == "cp") j.cpKind = (int)v; else if (k == "weapon") j.weapon = (int)v; else if (k == "r") j.m.at.r = v; else if (k == "laps") j.laps = v != 0.f; else if (k == "snap") j.snap = v != 0.f; }
    Log("jc: %s, %s hit %.1f %.1f %.1f, hover %d, ghost %d%s, %d props %d cps %d starts %d enemies %d weapons", c.c_str(), j.hitOk ? "" : "no", j.hit.x, j.hit.y, j.hit.z, j.hover, j.ghost, j.snapped ? " snapped" : "", (int)j.m.props.size(), (int)j.cps.size(), (int)j.m.spawns.size(), (int)j.m.enemies.size(), (int)j.m.weapons.size());
}
