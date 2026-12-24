// ---------------------------------------------------------------- every activity starts from its lobby (Corona.inc)
// Races, Survival, Deathmatch, Arena War and the heists: the activity's own settings on the settings page; Closed
// is for invited players only, Open shows in everyone's Jobs. A definition is built from its key, so that a member's screen
// shows the same activity as the host's (CoronaFromKey).

// ---- races: laps, vehicle class, vehicle
struct RaceColour { const char *name; int id; };
static const RaceColour RACE_COLOURS[] = {{"Default", -1}, {"Black", 0}, {"Graphite", 1}, {"Silver", 4}, {"Ice White", 111}, {"Red", 27}, {"Candy Red", 35}, {"Orange", 38}, {"Gold", 99},
                                          {"Race Yellow", 89}, {"Lime Green", 92}, {"Racing Green", 50}, {"Ultra Blue", 70}, {"Galaxy Blue", 61}, {"Purple", 71}, {"Hot Pink", 135}};
static const int NRACE_COLOURS = (int)(sizeof RACE_COLOURS / sizeof *RACE_COLOURS);
static std::vector<std::string> RaceClassVehicles(int idx, int cls) {
    std::vector<std::string> v;
    if (cls <= 0 || cls >= NRACE_CLASSES) v = g_raceList[idx].vehicles; else for (const char *m : RACE_CLASSES[cls].models) v.push_back(m);
    if (v.empty()) v.push_back("elegy");
    return v;
}
static std::string VehName(const std::string &model) {   // "Annis Elegy RH8", for a model
    uint32_t h = ModelHash(model);
    std::string make = Label(N<const char *>(N_GET_MAKE_NAME_FROM_VEHICLE_MODEL, h)), name = Label(N<const char *>(N_GET_DISPLAY_NAME_FROM_VEHICLE_MODEL, h));
    if (name.empty()) return model;
    return make.empty() ? name : make + " " + name;
}
// each racer's own choices, after the host's Play: a vehicle of the class, and its colour
static void RaceMine(CoronaDef &d, int idx, int cls) {
    std::vector<std::string> models = RaceClassVehicles(idx, cls), names;
    for (auto &m : models) names.push_back(VehName(m));
    CoronaOpt v{"Vehicle", names, 0, "Your vehicle for this race."}, c{"Color", {}, 0, "Your vehicle's color."};
    for (int i = 0; i < NRACE_COLOURS; ++i) c.values.push_back(RACE_COLOURS[i].name);
    int last = d.mine.size() == 2 ? d.mine[1].sel : 0;
    d.mine = {v, c}; d.mine[1].sel = last;
    d.onMine = [models](CoronaDef &def) {
        g_raceMyVehicle = models[std::min((int)models.size() - 1, def.mine[0].sel)];
        g_raceMyColour = RACE_COLOURS[def.mine[1].sel].id;
    };
    d.car = [models](CoronaDef &def, std::string &model, int &colour) {
        model = models[std::min((int)models.size() - 1, def.mine[0].sel)];
        colour = RACE_COLOURS[def.mine[1].sel].id;
    };
    if (!g_raceList[idx].grid.empty()) { d.stage = g_raceList[idx].grid[0].first; d.stageH = g_raceList[idx].grid[0].second; }
}
static CoronaDef RaceCorona(int idx, int clsForced = -1) {   // clsForced: a member's, the host's vehicle class
    const RaceDef &r = g_raceList[idx];
    CoronaDef d;
    d.type = r.type.empty() ? "Race" : r.type; d.icon = r.type == "Stunt Race" ? 19 : 2; d.minPlayers = 1;
    d.title = r.name;
    d.desc = (r.desc.empty() ? std::string(r.laps ? "A circuit race." : "A point-to-point race.") : r.desc) +
             (r.transforms.empty() ? "" : "  Transform race: purple checkpoints change your vehicle.") + "  Paid by position.";
    d.community = r.type.empty();
    d.author = r.author;
    d.theme = 1; d.maxPlayers = 8; d.payout = 12000;
    Vec3 t = r.trigger.x != 0.f ? r.trigger : (r.grid.empty() ? Pos(Me()) : r.grid[0].first);
    d.at = t;
    bool transform = !r.transforms.empty() || RaceOwnClass(r);   // no class to choose
    // Online's race lobby: laps, weather, time of day, traffic, catch up, slipstream, vehicle class, vehicle
    if (r.laps) { CoronaOpt o{"Laps", {}, std::clamp(r.defLaps > 0 ? r.defLaps - 1 : 2, 0, 9), "How many laps."}; for (int i = 1; i <= 10; ++i) o.values.push_back(std::to_string(i)); d.opts.push_back(o); }
    d.opts.push_back({"Weather", {RACE_WEATHER, RACE_WEATHER + 7}, r.weather, "Current keeps the session's weather."});
    d.opts.push_back({"Time of Day", {RACE_TOD, RACE_TOD + 4}, r.tod, "Current keeps the session's time."});
    d.opts.push_back({"Traffic", {RACE_TRAFFIC, RACE_TRAFFIC + 4}, 0, "The ambient traffic on the route."});
    d.opts.push_back({"Catch Up", {"Off", "On"}, 0, "Racers behind the leader get a little more power (online)."});
    d.opts.push_back({"Slipstream", {"Off", "On"}, 1, "Driving close behind another car gives you its slipstream."});
    if (!transform) { CoronaOpt o{"Vehicle Class", {}, 0, "The class everyone races in."}; for (int i = 0; i < NRACE_CLASSES; ++i) o.values.push_back(RACE_CLASSES[i].name); d.opts.push_back(o); }
    std::string file = r.file;
    bool laps = r.laps;
    int base = laps ? 1 : 0;   // the options after laps: weather, time of day, traffic, catch up, slipstream, then the class
    d.key = "r," + std::to_string(std::max(0, clsForced)) + "," + file;
    d.onChange = [idx, transform, base, file, clsForced](CoronaDef &def) {   // the vehicles to choose from follow the class
        int cls = clsForced >= 0 ? clsForced : transform ? 0 : def.opts[base + 5].sel;
        std::string key = "r," + std::to_string(cls) + "," + file;
        if (key != def.key || def.mine.empty()) { def.key = key; RaceMine(def, idx, cls); }
    };
    RaceMine(d, idx, std::max(0, clsForced));
    auto args = [laps, base, transform, idx](const std::vector<int> &sel, int &lapsOut, std::string &veh) {
        lapsOut = laps && !sel.empty() ? sel[0] + 1 : 1;
        veh = RaceClassVehicles(idx, transform ? 0 : sel[base + 5])[0];
        g_raceNextOpts.weather = sel[base]; g_raceNextOpts.tod = sel[base + 1]; g_raceNextOpts.traffic = sel[base + 2];
        g_raceNextOpts.catchup = sel[base + 3] == 1; g_raceNextOpts.slip = sel[base + 4] == 1;
    };
    d.onPlay = [file, args](const std::vector<int> &sel) { int l; std::string v; args(sel, l, v); RaceStartSolo(file, l, v); };
    d.openLobby = [file, args](const std::vector<int> &sel) { int l; std::string v; args(sel, l, v); RaceHostOnline(file, l, v); return g_race.phase == RP_LOBBY; };
    d.startLobby = [] { RaceHostStart(); };
    d.cancelLobby = [] { if (LO().jobUpdate) LO().jobUpdate(COOP_CLOSED, 0, 0, 0, 0, ""); g_race = RaceRun(); };
    return d;
}
static void OpenRaceCorona(int idx) { if (idx >= 0 && idx < (int)g_raceList.size()) OpenCorona(RaceCorona(idx)); }

// ---- Survival: the location's ten waves
static CoronaDef SvCorona(int loc) {
    const SvLoc &l = SvAt(loc);
    CoronaDef d;
    d.title = std::string("Survival: ") + l.name;
    d.desc = "Ten waves of enemies, each harder than the last. Paid by the waves you survive (" + Money(SV_PAYOUT) + " for all ten). Dying alone ends it.";
    if (loc >= JOB_TEST_ID) if (JobMap *m = JobMapOf(loc, true)) { d.community = true; d.author = m->author; if (!m->desc.empty()) d.desc = m->desc; }
    d.theme = 3; d.maxPlayers = 4; d.payout = SV_PAYOUT;
    d.at = V3(l.x, l.y, l.z);
    d.onPlay = [loc](const std::vector<int> &) { SvHost(loc, true); };
    d.openLobby = [loc](const std::vector<int> &) { SvHost(loc, false); return g_sv.phase == SVP_LOBBY; };
    d.startLobby = [] { SvHostStart(); };
    d.cancelLobby = [] { if (LO().jobUpdate) LO().jobUpdate(COOP_CLOSED, 0, 0, 0, 0, ""); g_sv = SvRun(); };
    d.key = "s," + std::to_string(loc); d.type = "Survival"; d.icon = 3;
    return d;
}
static void OpenSvCorona(int loc) { OpenCorona(SvCorona(loc)); }

// ---- Deathmatch: time limit, weapons (needs other players)
static CoronaDef DmCorona(int arena) {
    const DmArena &a = DmAt(arena);
    CoronaDef d;
    d.title = std::string("Deathmatch: ") + a.name;
    d.desc = "Every player for themselves. Most kills wins; paid by position.";
    JobMap *own = arena >= JOB_TEST_ID ? JobMapOf(arena, false) : nullptr;
    if (own) { d.community = true; d.author = own->author; if (!own->desc.empty()) d.desc = own->desc; }
    d.theme = 2; d.maxPlayers = 8; d.payout = 10000; d.solo = false;
    d.at = V3(a.x, a.y, a.z);
    d.opts.push_back({"Time Limit", {"5 min", "10 min", "15 min"}, own ? own->minutes / 5 - 1 : 1, ""});
    d.opts.push_back({"Weapons", {DM_LOADOUT_NAMES[0], DM_LOADOUT_NAMES[1], DM_LOADOUT_NAMES[2]}, own ? own->loadout : 1, "Given to everyone (with full armor) at every spawn."});
    d.openLobby = [arena](const std::vector<int> &sel) { DmHost(arena, 5 * (sel[0] + 1), sel[1]); return g_dm.phase == DP_LOBBY; };
    d.startLobby = [] { DmHostStart(); };
    d.cancelLobby = [] { if (LO().jobUpdate) LO().jobUpdate(COOP_CLOSED, 0, 0, 0, 0, ""); g_dm = DmRun(); };
    d.key = "d," + std::to_string(arena); d.type = "Deathmatch"; d.icon = 1; d.minPlayers = 2;
    return d;
}
static void OpenDmCorona(int arena) { OpenCorona(DmCorona(arena)); }

// ---- Arena War: mode, theme, map (the theme's playable ones), lighting, vehicle, bots, time, traps
static CoronaDef AwCorona() {
    CoronaDef d;
    d.title = "Arena War";
    d.desc = "Events in the Maze Bank Arena: every mode online against the other players, or alone against bots.";
    d.theme = 2; d.maxPlayers = 8; d.payout = 12000;
    d.at = V3(-376.f, -1862.f, 20.f);
    CoronaOpt mode{"Mode", {}, g_awSel[6] % AWM_COUNT, ""}; for (int i = 0; i < AWM_COUNT; ++i) mode.values.push_back(AW_MODES[i].name);
    CoronaOpt theme{"Theme", {"Apocalypse", "Sci-Fi", "Consumer Wasteland"}, g_awSel[0] % 3, "The arena's dressing and the vehicles' versions."};
    CoronaOpt light{"Lighting", {}, g_awSel[2] % NAW_LIGHTS, ""}; for (int i = 0; i < NAW_LIGHTS; ++i) light.values.push_back(AW_LIGHTS[i].name);
    CoronaOpt veh{"Vehicle", {}, g_awSel[3] % NAW_VEHS, "If you own this model, its upgrades come with it."}; for (int i = 0; i < NAW_VEHS; ++i) veh.values.push_back(AW_VEHS[i][0]);
    d.opts = {mode, theme, {"Map", {"1"}, 0, "The arena's layout."}, light, veh,
              {"Bots", {"0", "2", "4", "6", "8"}, g_awSel[4] % 5, "AI drivers in arena vehicles (playing alone)."},
              {"Time", {"5 min", "10 min", "15 min"}, g_awSel[5] % 3, ""},
              {"Traps", {"Off", "On"}, g_awSel[7] ? 1 : 0, "Flippers, fire pits, mines and spikes on the floor."}};
    d.onChange = [](CoronaDef &def) {   // the theme's playable maps; the mode's description
        int th = def.opts[1].sel;
        std::vector<std::string> maps;
        for (int m = 0; m < AW_THEMES[th].maps; ++m) if (!AwMapBare(th, m)) maps.push_back(std::to_string(m + 1));
        if (def.opts[2].values != maps) { def.opts[2].values = maps; def.opts[2].sel = 0; }
        def.opts[0].desc = AW_MODES[def.opts[0].sel].desc;
        def.solo = true;
    };
    auto apply = [](const std::vector<int> &sel) {
        g_awSel[6] = sel[0]; g_awSel[0] = sel[1];
        int th = sel[1], k = 0;
        for (int m = 0; m < AW_THEMES[th].maps; ++m) if (!AwMapBare(th, m)) { if (k == sel[2]) g_awSel[1] = m; ++k; }
        g_awSel[2] = sel[3]; g_awSel[3] = sel[4]; g_awSel[4] = sel[5]; g_awSel[5] = sel[6]; g_awSel[7] = sel[7];
    };
    d.onPlay = [apply](const std::vector<int> &sel) { apply(sel); AwStart(false); };
    d.openLobby = [apply](const std::vector<int> &sel) {
        apply(sel); AwStart(true); return g_aw.phase == AWP_LOBBY;
    };
    d.startLobby = [] { AwHostStart(); };
    d.cancelLobby = [] { if (LO().jobUpdate) LO().jobUpdate(COOP_CLOSED, 0, 0, 0, 0, ""); g_aw = AwRun(); };
    d.key = "a,0"; d.type = "Arena War"; d.icon = 25;
    return d;
}
static void OpenAwCorona() { OpenCorona(AwCorona()); }

// ---- heists: the next stage (prep or finale), co-op through the mission's job
static CoronaDef HeistCorona(int h, int st) {
    bool finale = st == HEISTS[h].stages - 1;
    CoronaDef d;
    d.title = std::string(HEISTS[h].name) + (finale ? " - Finale" : std::string(" - ") + HEISTS[h].stageNames[st]);
    // what the lobby says follows the Difficulty chosen
    auto text = [h, st, finale](CoronaDef &c, int diff) {
        int take = HEISTS[h].payout * (diff == 0 ? 50 : diff == 2 ? 125 : 100) / 100;
        c.desc = std::string("Lester: ") + HEISTS[h].desc + (finale ? "  The finale: " + Money(take) + "." : "  A prep for the finale.") +
                 (st == 0 ? "  Setup cost " + Money(HEISTS[h].fee) + "." : "");
        c.payout = finale ? take : 20000;
    };
    text(d, 1);
    d.onChange = [text](CoronaDef &c) { text(c, c.opts.empty() ? 1 : c.opts[0].sel); };
    d.theme = 0; d.maxPlayers = 4;
    d.at = Pos(Me());
    d.opts.push_back({"Difficulty", {"Easy", "Normal", "Hard"}, 1, finale ? "Easy: half the take, fewer enemies. Hard: a quarter more, and more of them." : "Easy: fewer enemies. Hard: more of them."});
    if (finale) {   // Online's cuts: the leader sets the crew's share of the take; the leader keeps the rest (at least 15%)
        CoronaOpt cut{"Crew Cut", {}, 2, "Each crew member's cut of the take. The rest is yours, the leader's (at least 15%)."};
        for (int p = 15; p <= 35; p += 5) cut.values.push_back(std::to_string(p) + "% each");
        d.opts.push_back(cut);
        d.memberPay = [h](const std::vector<int> &sel) { g_heistDiff = sel.empty() ? 1 : sel[0]; return HeistTake(h) * (15 + 5 * (sel.size() < 2 ? 2 : sel[1])) / 100; };
    }
    d.onPlay = [h, finale](const std::vector<int> &sel) { g_heistDiff = sel.empty() ? 1 : sel[0]; g_heistCut[h] = finale ? 15 + 5 * (sel.size() < 2 ? 2 : sel[1]) : 25; if (!HeistCanStart(h)) return; if (finale) HeistCutFor(h, CUT_FIN); StartHeist(h); };
    d.key = "h," + std::to_string(h) + "," + std::to_string(st); d.type = finale ? "Heist Finale" : "Heist Setup"; d.icon = 0;
    return d;
}
static void OpenHeistCorona(int h) {
    std::string why;
    if (!HeistUnlocked(h, why)) { Notify("~r~" + why); return; }
    OpenCorona(HeistCorona(h, g_heistStage[h]));
}

// ---- a member: the host's activity, from its key
static bool CoronaFromKey(const std::string &key, CoronaDef &out) {
    std::vector<std::string> f = Split(key, ',');
    if (f.size() < 2) return false;
    int a = std::atoi(f[1].c_str()), b = f.size() > 2 ? std::atoi(f[2].c_str()) : 0;
    if (f[0] == "c" && a >= 0 && a < NCONTACTS && b >= 0 && b < CONTACTS[a].count) { out = ContactCorona(a, b); return true; }
    if (f[0] == "s" && SvOk(a)) { out = SvCorona(a); return true; }
    if (f[0] == "d" && DmOk(a)) { out = DmCorona(a); return true; }
    if (f[0] == "a") { out = AwCorona(); return true; }
    if (f[0] == "h" && a >= 0 && a < NHEISTS && b >= 0 && b < HEISTS[a].stages) { out = HeistCorona(a, b); return true; }
    if (f[0] == "r" && f.size() > 2) {
        RefreshRaceList();
        std::string file = key.substr(f[0].size() + f[1].size() + 2);
        for (int i = 0; i < (int)g_raceList.size(); ++i) if (g_raceList[i].file == file) { out = RaceCorona(i, a); return true; }
    }
    return false;   // a race this game doesn't have
}
