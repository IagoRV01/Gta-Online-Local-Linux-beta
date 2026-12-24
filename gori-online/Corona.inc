// ---------------------------------------------------------------- the job lobby ("corona"), GTA Online's own
// An activity starts here, on the game's own lobby menu (CoronaFE.inc), page by page as in GTA Online:
//   SETTINGS   the host's settings, the job's details (Confirm Settings goes on)
//   INVITE     Matchmaking (Open / Closed), Auto Invite, Invite Players, Joined Players, Play; the players with their
//              status and rank; your character
//   PLAYERS    who to invite, one by one (or the joined players, for the host to kick)
//   READY      after Play, everyone's own choices (a race's vehicle and colour) and Ready; it starts when all are, or
//              when the time is up
// With other players the lobby is a server job in lobby state (the members are the server's); when it starts, they all go
// into the job's own session (the server's v11 sessions). Nobody joined: it is played alone, in a private session.
// Between the players (LocalOnline player messages, kinds "ji?", the first field is always the job's id):
//   jiv invite  jia accepted  jir declined  jih a member says hello  jii the host's answer (which activity)
//   jic closed / open  jik kicked  jig everyone to the READY page  jio ready
struct CoronaOpt { std::string name; std::vector<std::string> values; int sel = 0; std::string desc; };
struct CoronaDef {
    std::string title, desc;
    int theme = 0;                 // 0 mission, 1 race, 2 versus, 3 survival
    int maxPlayers = 4, payout = 0;
    Vec3 at{};                     // where it happens: the aerial view
    std::vector<CoronaOpt> opts;
    std::function<void(const std::vector<int> &)> onPlay;   // host: start it alone, with the settings' choices
    // activities with their own lobby job (races, deathmatches, survivals, Arena War): the lobby opens it, Play starts it
    std::function<bool(const std::vector<int> &)> openLobby;
    std::function<void()> startLobby, cancelLobby;
    std::function<void(CoronaDef &)> onChange;   // options that depend on others (a vehicle class's vehicles, a theme's maps)
    std::function<int(const std::vector<int> &)> memberPay;   // what each crew member is paid (a heist finale's cut); default half the payout
    bool solo = true;                            // false: needs other players (a deathmatch)
    std::string key;                             // which activity it is, for the other players' screens (CoronaFromKey)
    std::string type = "Mission"; int icon = 0;  // the details card: the job's type and its icon
    int minPlayers = 1, rank = 0;
    std::vector<CoronaOpt> mine;                 // each player's own choices, on the READY page
    bool community = false; std::string author;  // a race made by players (Menyoo files); who made it in the Creator
    std::function<void(CoronaDef &)> onMine;     // they changed, or were confirmed
    std::function<void(CoronaDef &, std::string &, int &)> car;   // a race: the vehicle and colour chosen, shown on its grid
    Vec3 stage{}; float stageH = 0.f;            // where it stands
};
enum CoronaPage { CRP_NONE, CRP_SETTINGS, CRP_INVITE, CRP_MEMBER, CRP_RESULTS, CRP_PLAYERS, CRP_JOINED, CRP_READY };
struct CoronaResultRow { std::string name; int rank = 0, kills = 0, deaths = 0, rp = 0, cash = 0; bool me = false; };
enum { CIN_NONE, CIN_SENT, CIN_JOINING, CIN_DECLINED, CIN_BUSY, CIN_LEFT, CIN_KICKED };
struct CoronaState {
    CoronaDef def;
    int page = CRP_NONE, sel = 0, cam = 0, lobbyType = 1;   // lobbyType 0 Closed (invited players only), 1 Open
    bool jobOpen = false;
    unsigned memberJob = 0;
    int resultsUntil = 0; bool passed = false; std::string why;
    std::vector<CoronaResultRow> results;
    std::function<void()> after;   // when the results board is done (the next job vote)
    std::function<void()> retry;   // a failed job's Quick Restart
    std::map<unsigned, int> invited;      // the host: what each player answered
    std::set<std::string> ready, was;     // who is ready; who was in the lobby (to tell who left)
    int readyUntil = 0, launchAt = 0, closedAt = 0, openedAt = 0, helloAt = 0, from = 0, flashUntil = 0;
    std::string flash;
    bool imReady = false;
};
static CoronaState g_cor;
static std::vector<std::string> g_lastCrew;   // the last job's other players
static bool CoronaFromKey(const std::string &key, CoronaDef &out);   // Coronas.inc

static bool CoronaActive() { return g_cor.page != CRP_NONE; }
static void CoronaSetLobby(int type);
static void CoronaOpenJob();
static void CoronaCancelJob();
static void CoronaCamera(bool on) {
    if (on) {
        Vec3 a = g_cor.def.at;
        if (a.x == 0.f && a.y == 0.f) a = Pos(Me());
        if (!g_cor.cam) g_cor.cam = N<int>(N_CREATE_CAM_WITH_PARAMS, "DEFAULT_SCRIPTED_CAMERA", a.x, a.y - 60.f, a.z + 110.f, -58.f, 0.f, 0.f, 55.f, 0, 2);
        N(N_SET_CAM_ACTIVE, g_cor.cam, 1);
        N(N_RENDER_SCRIPT_CAMS, 1, 1, 800, 1, 0, 0);
        N(N_SET_FOCUS_POS_AND_VEL, a.x, a.y, a.z, 0.f, 0.f, 0.f);
        N(N_SET_TIMECYCLE_MODIFIER, "hud_def_blur");
        N(N_FREEZE_ENTITY_POSITION, Me(), 1);
    } else {
        if (g_cor.cam) { N(N_RENDER_SCRIPT_CAMS, 0, 1, 800, 1, 0, 0); N(N_DESTROY_CAM, g_cor.cam, 0); g_cor.cam = 0; }
        N(N_CLEAR_FOCUS);
        N(N_CLEAR_TIMECYCLE_MODIFIER);
        N(N_FREEZE_ENTITY_POSITION, Me(), 0);
    }
}
// the READY page of a race: your vehicle on the start grid, the camera going round it
static struct { int veh = 0, colour = -2, at = 0; bool on = false; std::string model; } g_corCar;
static void CoronaCarTick(bool want) {
    want = want && g_cor.def.car;
    if (!want) {
        if (!g_corCar.on) return;
        if (g_corCar.veh && Exists(g_corCar.veh)) { int v = g_corCar.veh; N(N_SET_ENTITY_AS_MISSION_ENTITY, v, 1, 1); N(N_DELETE_VEHICLE, &v); }
        g_corCar.veh = 0; g_corCar.on = false; g_corCar.model.clear(); g_corCar.colour = -2;
        if (g_cor.cam) { N(N_DESTROY_CAM, g_cor.cam, 0); g_cor.cam = 0; CoronaCamera(true); }
        return;
    }
    std::string model; int colour = -1;
    g_cor.def.car(g_cor.def, model, colour);
    const Vec3 s = g_cor.def.stage;
    if (!g_corCar.on) { g_corCar.on = true; g_corCar.at = Now(); N(N_CLEAR_TIMECYCLE_MODIFIER); N(N_SET_FOCUS_POS_AND_VEL, s.x, s.y, s.z, 0.f, 0.f, 0.f); N(N_REQUEST_COLLISION_AT_COORD, s.x, s.y, s.z); }
    if (g_corCar.model != model || g_corCar.colour != colour) {
        uint32_t m = ModelHash(model);
        N(N_REQUEST_MODEL, m);
        if (NB(N<int>(N_HAS_MODEL_LOADED, m))) {   // the old one stays until the new one is here
            if (g_corCar.model != model) {
                if (g_corCar.veh && Exists(g_corCar.veh)) { int v = g_corCar.veh; N(N_SET_ENTITY_AS_MISSION_ENTITY, v, 1, 1); N(N_DELETE_VEHICLE, &v); }
                g_corCar.veh = N<int>(N_CREATE_VEHICLE, m, s.x, s.y, s.z, g_cor.def.stageH, 0, 0, 0);
                N(N_SET_ENTITY_AS_MISSION_ENTITY, g_corCar.veh, 1, 1);
                N<int>(N_SET_VEHICLE_ON_GROUND_PROPERLY, g_corCar.veh, 5.0f);
                N(N_FREEZE_ENTITY_POSITION, g_corCar.veh, 1);
                N(N_SET_VEHICLE_DIRT_LEVEL, g_corCar.veh, 0.f);
                N(N_SET_VEHICLE_ENGINE_ON, g_corCar.veh, 1, 1, 0);
            }
            if (colour >= 0) N(N_SET_VEHICLE_COLOURS, g_corCar.veh, colour, colour);
            g_corCar.model = colour < 0 && g_corCar.colour >= 0 && g_corCar.model == model ? "" : model;   // back to the default colour: a new one
            g_corCar.colour = colour;
            N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m);
        }
    }
    if (g_cor.cam) {
        float a = g_cor.def.stageH * 0.0174533f + 2.4f + (Now() - g_corCar.at) * 0.00012f;
        Vec3 c = g_corCar.veh && Exists(g_corCar.veh) ? Pos(g_corCar.veh) : s;
        float d = 6.4f;   // a car; further off for a truck, a boat or an aircraft
        if (g_corCar.veh && Exists(g_corCar.veh)) {
            Vec3 mn{}, mx{}; N(N_GET_MODEL_DIMENSIONS, N<uint32_t>(N_GET_ENTITY_MODEL, g_corCar.veh), &mn, &mx);
            d = std::max(6.4f, std::min(30.f, std::max(mx.y - mn.y, mx.x - mn.x) * 1.35f));
        }
        N(N_SET_CAM_COORD, g_cor.cam, c.x + std::sin(a) * d, c.y + std::cos(a) * d, c.z + d * 0.235f);
        N(N_POINT_CAM_AT_COORD, g_cor.cam, c.x, c.y, c.z + 0.95f);
        N(N_SET_CAM_FOV, g_cor.cam, 45.f);
    }
}
// the other players here: net id, name, rank, busy (in an activity)
struct CorPeer { unsigned id = 0; std::string name; int rank = 1; bool busy = false; };
static std::vector<CorPeer> CoronaPeers() {
    std::vector<CorPeer> out;
    if (!LO().getPlayers || !YouActive()) return out;
    std::vector<char> buf(8192);
    LO().getPlayers(buf.data(), (int)buf.size());
    for (const std::string &line : Split(buf.data(), '\n')) {
        auto f = Split(line, '|');
        if (f.size() < 6 || f[5] != "1") continue;
        CorPeer p; p.id = (unsigned)std::strtoul(f[0].c_str(), nullptr, 10); p.name = f[1]; p.rank = std::max(1, std::atoi(f[2].c_str())); p.busy = (std::atoi(f[3].c_str()) & 2) != 0;
        out.push_back(p);
    }
    return out;
}
static std::string CorMe() {
    if (g_myName.empty() && LO().getPlayerName) { char b[64] = {0}; LO().getPlayerName(b, sizeof b); g_myName = b; }
    return g_myName.empty() ? "You" : g_myName;
}
static bool CoronaHost() { return g_cor.page != CRP_NONE && !g_cor.memberJob; }
static std::vector<std::string> CoronaJoined() {   // the lobby's other players, as the server has them
    std::vector<std::string> out;
    if (!g_coop.id || (CoronaHost() && !(g_cor.jobOpen && g_coop.hosting))) return out;
    for (auto &m : Split(g_coop.members, ',')) if (!m.empty() && m != "you" && m != CorMe()) out.push_back(m);
    return out;
}
static void CorSend(unsigned to, const char *kind, const std::string &rest = "") {
    if (LO().sendPlayerMessage && g_coop.id) LO().sendPlayerMessage(to, kind, (std::to_string(g_coop.id) + "|" + rest).c_str());
}
static void CorFlash(const std::string &t, int ms = 4000) { g_cor.flash = t; g_cor.flashUntil = Now() + ms; }   // under the menu, for a moment

static void OpenCorona(const CoronaDef &d) {
    if (g_mActive || CoronaActive()) { Notify("~r~Finish your current job first."); return; }
    CloseMenu();
    g_cor = CoronaState();
    g_cor.def = d;
    if (g_cor.def.onChange) g_cor.def.onChange(g_cor.def);
    g_cor.page = d.opts.empty() ? CRP_INVITE : CRP_SETTINGS;
    g_cor.openedAt = Now();
    CoronaCamera(true);
    if (g_cor.page == CRP_INVITE) CoronaOpenJob();
    Sound("SELECT", "HUD_FREEMODE_SOUNDSET");
    Log("corona: %s", d.title.c_str());
}
static void CloseCorona(bool cancelJob) {
    if (cancelJob) CoronaCancelJob();
    CoronaCarTick(false);
    FeClose();
    CoronaCamera(false);
    g_cor.page = CRP_NONE;
    g_noPauseUntil = Now() + 1200;   // the Esc that closed it opens nothing else
}
static std::vector<int> CoronaSel() { std::vector<int> sel; for (auto &o : g_cor.def.opts) sel.push_back(o.sel); return sel; }
// the lobby's server job, so that the others can come in
static void CoronaOpenJob() {
    if (g_cor.jobOpen || !CoopAvailable() || g_cor.def.maxPlayers < 2) return;
    if (g_cor.def.openLobby) g_cor.jobOpen = g_cor.def.openLobby(CoronaSel());
    else {
        int pay = g_cor.def.memberPay ? g_cor.def.memberPay(CoronaSel()) : g_cor.def.payout / 2;
        g_cor.jobOpen = LO().jobOpen(g_cor.def.title.c_str(), Pos(Me()).x, Pos(Me()).y, Pos(Me()).z, pay);
        g_coopLobbyOpen = g_cor.jobOpen;
    }
    Log("corona: lobby job %s", g_cor.jobOpen ? "open" : "not opened");
}
static void CoronaCancelJob() {
    if (!g_cor.jobOpen) return;
    if (g_cor.def.cancelLobby) g_cor.def.cancelLobby();
    else if (LO().jobUpdate) LO().jobUpdate(COOP_CLOSED, 0, 0, 0, 0, "");
    g_cor.jobOpen = false; g_coopLobbyOpen = false;
    g_cor.invited.clear(); g_cor.was.clear();
}
static void CoronaSetLobby(int type) {   // Matchmaking: 1 Open (in everyone's Jobs), 0 Closed (invited players only)
    g_cor.lobbyType = type;
    CoronaOpenJob();
    g_cor.closedAt = 0;
    if (g_cor.jobOpen) CorSend(0, "jic", type ? "0" : "1");
}
static void CoronaInvite(const CorPeer &p) {
    CoronaOpenJob();
    if (!g_cor.jobOpen || !g_coop.id) { CorFlash("The lobby is not open yet. Try again in a moment."); return; }
    CorSend(p.id, "jiv", CorMe() + "|" + g_cor.def.title.substr(0, 60) + "|" + g_cor.def.type);
    g_cor.invited[p.id] = CIN_SENT;
    Log("corona: invited %s", p.name.c_str());
}
static int CoronaInviteAll(bool lastCrew) {
    int n = 0;
    std::vector<std::string> in = CoronaJoined();
    for (const CorPeer &p : CoronaPeers()) {
        if (p.busy || std::find(in.begin(), in.end(), p.name) != in.end()) continue;
        if (lastCrew && std::find(g_lastCrew.begin(), g_lastCrew.end(), p.name) == g_lastCrew.end()) continue;
        CoronaInvite(p); ++n;
    }
    return n;
}
// everything is chosen: it starts. With members it is the lobby's job; alone, a private one.
static void CoronaLaunch() {
    std::vector<int> sel = CoronaSel();
    std::vector<std::string> crew = CoronaJoined();
    g_lastCrew = crew;
    if (g_cor.def.onMine) g_cor.def.onMine(g_cor.def);
    auto play = g_cor.def.onPlay;
    if (crew.empty() && g_cor.def.solo) { if (g_cor.jobOpen) { CoronaCancelJob(); Wait(250); } }   // nobody came
    else if (g_cor.def.startLobby) { auto start = g_cor.def.startLobby; play = [start](const std::vector<int> &) { start(); }; }
    if (!g_cor.def.key.empty()) {   // Recently Played Jobs
        std::string k = g_cor.def.key;
        g_recentJobs.erase(std::remove(g_recentJobs.begin(), g_recentJobs.end(), k), g_recentJobs.end());
        g_recentJobs.insert(g_recentJobs.begin(), k);
        if (g_recentJobs.size() > 10) g_recentJobs.resize(10);
    }
    N(N_DO_SCREEN_FADE_OUT, 400); Wait(450);
    CoronaCarTick(false);
    FeClose();
    CoronaCamera(false);
    g_cor.page = CRP_NONE;
    g_noPauseUntil = Now() + 1200;
    Sound("CONTINUE", "HUD_FRONTEND_DEFAULT_SOUNDSET");
    Log("corona: launch with %d others", (int)crew.size());
    if (play) play(sel);
    N(N_DO_SCREEN_FADE_IN, 600);
}
static void CoronaReadyPage(int ms) {
    g_cor.page = CRP_READY; g_cor.sel = 0; g_cor.ready.clear(); g_cor.imReady = false; g_cor.launchAt = 0;
    g_cor.readyUntil = Now() + ms;
}
static void CoronaSetReady(bool on) {
    g_cor.imReady = on;
    if (on) g_cor.ready.insert(CorMe()); else g_cor.ready.erase(CorMe());
    CorSend(0, "jio", CorMe() + "|" + (on ? "1" : "0"));
    if (g_cor.def.onMine) g_cor.def.onMine(g_cor.def);
}
static void CoronaPlay() {
    bool crew = !CoronaJoined().empty();
    if (!g_cor.def.solo && !crew) { CorFlash("You need at least one more player to start this Job."); Sound("ERROR", "HUD_FREEMODE_SOUNDSET"); return; }
    if (g_cor.page != CRP_READY && (crew || !g_cor.def.mine.empty())) {   // everyone's own choices first
        CoronaReadyPage(45000);
        if (crew) CorSend(0, "jig", "45");
        return;
    }
    CoronaLaunch();
}
// a member of someone's lobby: the same screen
static void CoronaMember(unsigned jobId, const std::string &title) {
    if (CoronaActive() || g_mActive) return;
    CloseMenu();
    g_cor = CoronaState();
    g_cor.def.title = title.empty() ? "Job" : title;
    g_cor.memberJob = jobId;
    g_cor.page = CRP_MEMBER;
    g_cor.openedAt = Now();
    for (const CoopJob &j : g_coopJobs) if (j.id == jobId) { g_cor.def.at = j.start; if (title.empty()) g_cor.def.title = j.title; }
    CoronaCamera(true);
    Log("corona: member of job %u", jobId);
}
static void CoronaLeave() {   // a member goes
    g_corLeftJob = g_coop.id; g_corLeftAt = Now();
    CoopJoin(0);
    CloseCorona(false);
}

// ---- invites that arrive: on the phone's feed, E accepts; also in Jobs
struct CorInvite { unsigned job = 0, from = 0; std::string host, title, type; int at = 0; };
static std::vector<CorInvite> g_corInvites;
static std::set<unsigned> g_corClosed;   // closed lobbies: only the invited see them in Jobs
static bool CoronaHidden(unsigned job) {   // a closed lobby we were not invited to
    if (!g_corClosed.count(job)) return false;
    for (const CorInvite &i : g_corInvites) if (i.job == job) return false;
    return true;
}
static void CorInviteFeed(const CorInvite &v) {   // Online's text: the host's picture, their name, "Job Invite"
    int ped = LO().getPlayerPed ? LO().getPlayerPed(v.from) : 0, shot = 0;
    std::string pic = "CHAR_MP_FM_CONTACT";
    if (ped && Exists(ped)) {
        shot = N<int>(N_REGISTER_PEDHEADSHOT, ped);
        for (int i = 0; i < 40 && !NB(N<int>(N_IS_PEDHEADSHOT_READY, shot)); ++i) Wait(25);
        if (NB(N<int>(N_IS_PEDHEADSHOT_READY, shot)) && NB(N<int>(N_IS_PEDHEADSHOT_VALID, shot))) pic = N<const char *>(N_GET_PEDHEADSHOT_TXD_STRING, shot);
    }
    if (pic == "CHAR_MP_FM_CONTACT") { N(N_REQUEST_STREAMED_TEXTURE_DICT, pic.c_str(), 0); for (int k = 0; k < 20 && !NB(N<int>(N_HAS_STREAMED_TEXTURE_DICT_LOADED, pic.c_str())); ++k) Wait(25); }
    N(N_BEGIN_TEXT_COMMAND_THEFEED_POST, "STRING");
    N(N_ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME, ("Join my " + v.type + ": ~y~" + v.title + "~s~.").c_str());
    N(N_END_TEXT_COMMAND_THEFEED_POST_MESSAGETEXT, pic.c_str(), pic.c_str(), 1, 7, v.host.c_str(), "Job Invite");
    N(N_END_TEXT_COMMAND_THEFEED_POST_TICKER, 0, 1);
    Sound("Text_Arrive_Tone", "Phone_SoundSet_Default");
    if (shot) N(N_UNREGISTER_PEDHEADSHOT, shot);
}
static void CoronaAccept(CorInvite v) {
    if (g_mActive || InActivity()) { Notify("~r~Finish your current job first."); return; }
    if (CoronaActive()) { if (g_cor.memberJob) CoopJoin(0); CloseCorona(true); Wait(300); }
    CloseMenu();
    g_corLeftJob = 0;
    if (LO().sendPlayerMessage) LO().sendPlayerMessage(v.from, "jia", (std::to_string(v.job) + "|").c_str());
    g_corInvites.erase(std::remove_if(g_corInvites.begin(), g_corInvites.end(), [&](const CorInvite &i) { return i.job == v.job; }), g_corInvites.end());
    CoopJoin(v.job);
    Log("corona: accepted %s's invite to job %u", v.host.c_str(), v.job);
}
static void CoronaMessage(unsigned from, const std::string &kind, const std::string &text) {
    std::vector<std::string> a = Split(text, '|');
    unsigned job = (unsigned)std::strtoul(a[0].c_str(), nullptr, 10);
    if (!job) return;
    bool here = CoronaActive() && g_coop.id == job, host = here && CoronaHost();
    std::string who;
    for (const CorPeer &p : CoronaPeers()) if (p.id == from) who = p.name;
    if (kind == "jiv" && a.size() >= 4) {
        if (here) return;
        if (InActivity()) { LO().sendPlayerMessage(from, "jir", (std::to_string(job) + "|busy").c_str()); return; }
        g_corInvites.erase(std::remove_if(g_corInvites.begin(), g_corInvites.end(), [&](const CorInvite &i) { return i.job == job; }), g_corInvites.end());
        CorInvite v; v.job = job; v.from = from; v.host = a[1]; v.title = a[2]; v.type = a[3]; v.at = Now();
        g_corInvites.push_back(v);
        CorInviteFeed(v);
        Log("corona: %s invites us to \"%s\"", v.host.c_str(), v.title.c_str());
    } else if (kind == "jia" && host) g_cor.invited[from] = CIN_JOINING;
    else if (kind == "jir" && host) g_cor.invited[from] = a.size() > 1 && a[1] == "busy" ? CIN_BUSY : CIN_DECLINED;
    else if (kind == "jih" && host) LO().sendPlayerMessage(from, "jii", (std::to_string(job) + "|" + g_cor.def.key).c_str());
    else if (kind == "jii" && here && !host && a.size() > 1 && g_cor.def.key.empty()) {   // which activity: the same details as the host's
        CoronaDef d;
        std::string key = text.substr(a[0].size() + 1);
        if (CoronaFromKey(key, d)) { d.key = key; g_cor.def = d; }
        else g_cor.def.key = "?";
    } else if (kind == "jic" && a.size() > 1) { if (a[1] == "1") g_corClosed.insert(job); else g_corClosed.erase(job); }
    else if (kind == "jik" && here && !host && who == g_coop.host) {
        CoronaLeave();
        Notify(FeText("FM_COR_KICK", "You have been kicked from the Job."));
    } else if (kind == "jig" && here && !host && who == g_coop.host && g_cor.page != CRP_READY) CoronaReadyPage(std::max(5, a.size() > 1 ? std::atoi(a[1].c_str()) : 45) * 1000);
    else if (kind == "jio" && here && a.size() > 2) { if (a[2] == "1") g_cor.ready.insert(a[1]); else g_cor.ready.erase(a[1]); }
}
static int g_corAskAt = -100000;   // the invite prompt has the E key (a corona you stand in waits)
static void CoronaInviteTick() {
    for (size_t i = 0; i < g_coopNew.size();) {   // a new open lobby in the session
        if (Now() < g_coopNew[i].second) { ++i; continue; }
        unsigned id = g_coopNew[i].first;
        g_coopNew.erase(g_coopNew.begin() + i);
        bool invited = false;
        for (const CorInvite &v : g_corInvites) if (v.job == id) invited = true;
        for (const CoopJob &j : g_coopJobs)
            if (j.id == id && !invited && !g_corClosed.count(id) && g_coop.id != id && j.status == COOP_LOBBY)
                Notify("~b~" + j.host + "~s~ is setting up ~y~" + j.title + "~s~. Join from Jobs in the Interaction Menu or on your phone.");
    }
    if (g_corInvites.empty()) return;
    for (size_t i = 0; i < g_corInvites.size();) {   // gone with its lobby, or after five minutes
        bool there = false;
        for (const CoopJob &j : g_coopJobs) if (j.id == g_corInvites[i].job && j.status == COOP_LOBBY) there = true;
        if ((!there && Now() - g_corInvites[i].at > 8000) || Now() - g_corInvites[i].at > 300000) g_corInvites.erase(g_corInvites.begin() + i); else ++i;
    }
    if (g_corInvites.empty() || CoronaActive() || g_mActive || g_menuOpen) return;
    CorInvite v = g_corInvites.back();
    if (Now() - v.at > 30000) return;   // later on: from Jobs
    g_corAskAt = Now();
    Help("Press ~INPUT_CONTEXT~ to join ~b~" + v.host + "~s~'s job: ~y~" + v.title);
    if (JustPressed(51)) CoronaAccept(v);
}

// ---- results ("Continue"), filled by the activity
static void CoronaResults(const std::string &title, bool passed, const std::string &why, const std::vector<CoronaResultRow> &rows) {
    g_cor = CoronaState();
    g_cor.def.title = title;
    g_cor.page = CRP_RESULTS; g_cor.passed = passed; g_cor.why = why; g_cor.results = rows;
    int rp = 0; long long cash = 0;
    for (const CoronaResultRow &r : rows) if (r.me) { rp = r.rp; cash = r.cash; }
    // Online's end screen first (MISSION PASSED / FAILED, the time, the RP and the cash), then this board
    JobCelebrate(title, 0, passed, g_jobStartedAt ? Now() - g_jobStartedAt : 0, g_rp - rp, rp, cash, why);
    g_cor.resultsUntil = Now() + g_celShowMs + 15000;
}

// ---- the results board (the lobby's own pages are the game's menu)
static void CoronaDrawResults() {
    if (JobCelebrating()) return;   // the end screen first
    N(N_HIDE_HUD_AND_RADAR_THIS_FRAME);
    static const int THEME[4][3] = {{44, 94, 159}, {197, 44, 132}, {178, 40, 40}, {72, 140, 60}};
    {
        std::vector<JobBoardRow> rows; int pos = 1;
        for (auto &r : g_cor.results) {
            JobBoardRow row; row.me = r.me;
            row.cells = {std::to_string(pos++) + "   " + r.name, std::to_string(r.kills), std::to_string(r.deaths), std::to_string(r.rp), Money(r.cash)};
            rows.push_back(row);
        }
        JobBoard(g_cor.def.title, g_cor.passed ? "~g~PASSED" : "~r~FAILED" + std::string(g_cor.why.empty() ? "" : "~s~  " + g_cor.why), THEME[std::max(0, std::min(3, g_cor.def.theme))],
                 {{"POSITION", 0.f}, {"KILLS", 0.52f}, {"DEATHS", 0.64f}, {"RP", 0.76f}, {"CASH", 0.9f}}, rows, 4);
        int left = std::max(0, (g_cor.resultsUntil - Now()) / 1000);
        std::vector<std::pair<int, std::string>> keys = {{201, "Continue (0:" + std::string(left < 10 ? "0" : "") + std::to_string(left) + ")"}};
        if (g_cor.retry) keys.push_back({22, "Quick Restart"});
        Buttons(keys);
        return;
    }
}

// ---- the pages
static std::string CorClock(int ms) { int s = std::max(0, (ms + 999) / 1000); char b[16]; std::snprintf(b, sizeof b, "%d:%02d", s / 60, s % 60); return b; }
static std::array<float, 7> CorSkills(int rank) { std::array<float, 7> o{}; for (int i = 0; i < 7; ++i) o[i] = std::min(5, 1 + (rank + i * 3) / 12) / 5.f; return o; }
enum { CA_NONE, CA_OPT, CA_CONFIRM, CA_MATCH, CA_AUTO, CA_INVITE, CA_LAST, CA_JOINED, CA_PLAY, CA_MINE, CA_READY };
struct CorAct { int act = CA_NONE, i = 0; };
static std::vector<CorAct> g_corActs;        // what each row of the page does
static std::vector<CorPeer> g_corList;       // the PLAYERS / JOINED page's rows
static std::vector<std::string> g_corHelp;   // each row's help

static void CoronaDetails(const CoronaDef &d, std::vector<FeDetail> &out) {   // the details card's rows
    std::string span = d.minPlayers == d.maxPlayers ? std::to_string(d.maxPlayers) : std::to_string(std::max(d.solo ? 1 : 2, d.minPlayers)) + "-" + std::to_string(d.maxPlayers);
    out.push_back({"Created By", d.community ? d.author.empty() ? "Community" : d.author : "Rockstar Games", -1});
    out.push_back({"Type", d.type, d.icon});
    out.push_back({"Players", span, -1});
    if (d.rank) out.push_back({"Rank", std::to_string(d.rank), -1});
    if (d.payout) out.push_back({"Cash", Money(d.payout), -1});
    if ((d.at.x != 0.f || d.at.y != 0.f) && Dist2(Pos(Me()), d.at) > 3.f) {   // a heist is planned where you stand: it has no place to show
        std::string z = Label(N<const char *>(N_GET_NAME_OF_ZONE, d.at.x, d.at.y, d.at.z));
        if (!z.empty()) out.push_back({"Area", z, -1});
        char km[24]; std::snprintf(km, sizeof km, "%.2f km", Dist2(Pos(Me()), d.at) / 1000.f);
        out.push_back({"Distance", km, -1});
    }
}
static FeView CoronaView() {
    FeView v;
    CoronaDef &d = g_cor.def;
    static const int HUE[4] = {116, 116, 116, 116};
    v.hue = HUE[std::max(0, std::min(3, d.theme))];
    v.title = d.title; v.desc = FePlain(d.desc);
    g_corActs.clear(); g_corHelp.clear();
    auto row = [&](int act, int i, FeRow r, const std::string &help) { v.rows.push_back(r); g_corActs.push_back({act, i}); g_corHelp.push_back(help); };
    int myRank = LevelOf(g_rp);
    std::string me = CorMe();
    std::vector<CorPeer> peers = CoronaPeers();
    std::vector<std::string> in = CoronaJoined();
    auto rankOf = [&](const std::string &n) { for (auto &p : peers) if (p.name == n) return p.rank; return 1; };
    std::string host = g_cor.memberJob ? g_coop.host : me;
    std::string HOST = FeText("FM_PLY_HOST", "HOST"), JOINED = FeText("FM_PLY_JOINED", "JOINED"), INVITED = FeText("FM_PLY_INVITED", "INVITED"), JOINING = FeText("FM_PLY_JOINING", "JOINING");
    bool readyPage = g_cor.page == CRP_READY;
    // the players' column: the host first, then the joined ones, then who has been invited
    auto add = [&](const std::string &n, int rank, const std::string &st, int col) { FePlayer p; p.name = n; p.rank = rank; p.status = st; p.colour = col; v.players.push_back(p); };
    auto status = [&](const std::string &n, bool isHost) {
        if (readyPage && g_cor.ready.count(n)) return std::make_pair(std::string("READY"), 18);
        return isHost ? std::make_pair(HOST, 116) : std::make_pair(JOINED, 18);
    };
    auto s0 = status(host, true);
    add(host, host == me ? myRank : rankOf(host), s0.first, s0.second);
    if (g_cor.memberJob) { auto s = status(me, false); add(me, myRank, s.first, s.second); }
    for (auto &n : in) if (n != host) { auto s = status(n, false); add(n, rankOf(n), s.first, s.second); }
    int count = (int)v.players.size();
    if (CoronaHost() && !readyPage)
        for (auto &p : peers) {
            auto it = g_cor.invited.find(p.id);
            if (it == g_cor.invited.end() || std::find(in.begin(), in.end(), p.name) != in.end()) continue;
            if (it->second == CIN_SENT) add(p.name, p.rank, INVITED, 12);
            else if (it->second == CIN_JOINING) add(p.name, p.rank, JOINING, 12);
        }
    v.slots = std::min(16, std::max(d.maxPlayers, count));
    std::string span = d.minPlayers == d.maxPlayers ? std::to_string(d.maxPlayers) : std::to_string(std::max(d.solo ? 1 : 2, d.minPlayers)) + "-" + std::to_string(d.maxPlayers);
    v.tab[1] = "PLAYERS " + std::to_string(count) + " OF " + span;
    v.who = me; v.whoRank = myRank; v.skills = CorSkills(myRank); v.ped = Me();

    if (g_cor.page == CRP_SETTINGS) {
        v.page = FEP_SETTINGS;
        v.tab[0] = FeText("PM_SCR_SET", "SETTINGS"); v.tab[2] = FeText("PM_SCR_DET", "DETAILS");
        for (int i = 0; i < (int)d.opts.size(); ++i) { FeRow r; r.type = 0; r.label = d.opts[i].name; r.value = d.opts[i].values[d.opts[i].sel]; row(CA_OPT, i, r, d.opts[i].desc); }
        FeRow c; c.type = 2; c.label = "Confirm Settings"; row(CA_CONFIRM, 0, c, "Confirm the settings and go on to invite players.");
        v.card = d.title; v.verified = !d.community;
        JobPhoto(JobPhotoIdOf(d.key, d.title), v.txd, v.tex);
        CoronaDetails(d, v.details);
    } else if (g_cor.page == CRP_INVITE || g_cor.page == CRP_MEMBER) {
        v.page = FEP_LOBBY;
        bool mem = g_cor.page == CRP_MEMBER, online = CoopAvailable() && d.maxPlayers > 1;
        v.tab[0] = mem ? "LOBBY" : FeText("PM_SCR_IVP", "INVITE PLAYERS"); v.tab[2] = FeText("COR_YOUR_CHAR", "YOUR CHARACTER");
        if (online) {
            FeRow r; r.type = 0; r.label = "Matchmaking"; r.off = mem;
            bool closed = mem ? g_corClosed.count(g_coop.id) > 0 : !g_cor.lobbyType;
            r.value = closed ? "Closed" : "Open";
            row(CA_MATCH, 0, r, mem ? "Only the host can change this." : closed ? "Closed: only the players you invite can join." : "Open: any player in the session can join from Jobs.");
            FeRow a; a.label = "Auto Invite"; row(CA_AUTO, 0, a, "Send an invite to every player in the session who is not on a Job.");
            FeRow b; b.label = "Invite Players"; row(CA_INVITE, 0, b, "Choose which players of the session to invite.");
            if (!g_lastCrew.empty()) { FeRow l; l.label = "Invite Players From Last Job"; row(CA_LAST, 0, l, "Invite the players from your last Job."); }
            if (!in.empty() || mem) { FeRow j; j.label = "Joined Players"; row(CA_JOINED, 0, j, mem ? "The players in this lobby." : "The players in this lobby. Select one to remove them from the Job."); }
        }
        if (!mem) { FeRow p; p.type = 2; p.label = "Play"; row(CA_PLAY, 0, p, !online ? "Start the Job." : in.empty() ? "Start the Job alone." : "Start the Job with the players in the lobby."); }
    } else if (g_cor.page == CRP_READY) {
        v.page = FEP_LOBBY;
        v.tab[0] = d.mine.empty() ? "READY" : "OPTIONS"; v.tab[2] = FeText("COR_YOUR_CHAR", "YOUR CHARACTER");
        for (int i = 0; i < (int)d.mine.size(); ++i) { FeRow r; r.type = 0; r.label = d.mine[i].name; r.value = d.mine[i].values[d.mine[i].sel]; r.off = g_cor.imReady; row(CA_MINE, i, r, d.mine[i].desc); }
        FeRow r; r.type = 2; r.label = g_cor.imReady ? "Not Ready" : in.empty() && !g_cor.memberJob ? "Start" : "Ready";
        row(CA_READY, 0, r, g_cor.imReady ? "Waiting for the other players." : "Press when you are ready to play. The Job starts when everyone is, or when the time runs out.");
        if (d.car) {   // Online's race page: your vehicle in the middle, the racers at the right
            v.page = FEP_RACE;
            v.tab[2] = v.tab[1]; v.tab[1] = "";
            std::string model; int colour;
            d.car(d, model, colour);
            uint32_t h = ModelHash(model);
            v.card = Label(N<const char *>(N_GET_DISPLAY_NAME_FROM_VEHICLE_MODEL, h));
            v.carClass = Label(("VEH_CLASS_" + std::to_string(N<int>(N_GET_VEHICLE_CLASS_FROM_NAME, h))).c_str());
            v.carState = g_cor.imReady ? "READY" : "";
        }
        if (!in.empty() || g_cor.memberJob) v.tab[0] += " " + CorClock(g_cor.readyUntil - Now());
    } else {   // CRP_PLAYERS, CRP_JOINED
        v.page = FEP_INVITE;
        bool joined = g_cor.page == CRP_JOINED;
        v.tab[0] = joined ? FeText("PM_SCR_JOP", "JOINED PLAYERS") : FeText("PM_SCR_IVP", "INVITE PLAYERS"); v.tab[1] = ""; v.tab[2] = "";
        v.players.clear(); g_corList.clear();
        for (auto &p : peers) {
            bool isIn = std::find(in.begin(), in.end(), p.name) != in.end() || (g_cor.memberJob && p.name == host);
            if (joined != isIn && joined) continue;
            g_corList.push_back(p);
            int st = isIn ? -1 : g_cor.invited.count(p.id) ? g_cor.invited[p.id] : p.busy ? CIN_BUSY : CIN_NONE;
            std::string t = isIn ? (p.name == host ? HOST : JOINED) : st == CIN_SENT ? INVITED : st == CIN_JOINING ? JOINING : st == CIN_DECLINED ? FeText("FM_PLY_REJ", "REJECTED") :
                            st == CIN_BUSY ? FeText("FM_PLY_BUSY", "BUSY") : st == CIN_LEFT ? FeText("FM_PLY_LEFT", "LEFT") : st == CIN_KICKED ? "KICKED" : "";
            add(p.name, p.rank, t, isIn ? (p.name == host ? 116 : 18) : st == CIN_SENT || st == CIN_JOINING ? 12 : 6);
        }
        v.slots = std::max(1, (int)v.players.size());
        if (g_corList.empty()) { FePlayer p; p.name = "No players"; v.players.push_back(p); }
        int i = std::min(g_cor.sel, (int)g_corList.size() - 1);
        v.who = ""; v.ped = 0;
        if (i >= 0) { const CorPeer &p = g_corList[i]; v.who = p.name; v.whoRank = p.rank; v.skills = CorSkills(p.rank); v.ped = LO().getPlayerPed ? LO().getPlayerPed(p.id) : 0; }
    }
    int n = v.page == FEP_INVITE ? (int)v.players.size() : (int)v.rows.size();
    if (g_cor.sel >= n) g_cor.sel = std::max(0, n - 1);
    v.sel = g_cor.sel;
    if (Now() < g_cor.flashUntil) v.help = g_cor.flash;
    else if (g_cor.sel < (int)g_corHelp.size()) v.help = g_corHelp[g_cor.sel];
    if (g_cor.page == CRP_MEMBER && Now() >= g_cor.flashUntil) v.help += (v.help.empty() ? "" : " ") + std::string("Waiting for ") + g_coop.host + " to start the Job.";
    return v;
}
static bool CoronaAsk(const char *line, const char *ours) {   // the game's own alert screen: yes or no
    FeClose();
    bool known = *line && !Label(line).empty();
    int t0 = Now(); bool yes = false;
    while (true) {
        for (int c = 0; c < 360; ++c) N(N_DISABLE_CONTROL_ACTION, 0, c, 1);
        N(N_HIDE_HUD_AND_RADAR_THIS_FRAME);
        // "Confirm", as fmmc_launcher asks. Substring flag 1: the text is literal (a player's name in the scripts); 0 takes it for a label
        if (known) N(N_SET_WARNING_MESSAGE_WITH_HEADER, "FM_CSC_QUIT", line, 36, 0, 0, -1, 0, 0, 1, 0);
        else N(N_SET_WARNING_MESSAGE_WITH_HEADER_AND_SUBSTRING_FLAGS, "FM_CSC_QUIT", "STRING", 36, "", 0, -1, 1, ours, 0, 1, 0);
        Wait(0);
        if (Now() - t0 < 300) continue;
        auto rel = [](int c) { return NB(N<int>(N_IS_CONTROL_JUST_RELEASED, 2, c)) || NB(N<int>(N_IS_DISABLED_CONTROL_JUST_RELEASED, 2, c)); };
        if (rel(201)) { yes = true; break; }
        if (rel(202) || Now() - t0 > 60000) break;
    }
    g_noPauseUntil = yes ? Now() + 1200 : 0;
    g_cor.openedAt = Now();
    return yes;
}

// ---- each frame
static void CoronaBack() {
    Sound("BACK", "HUD_FREEMODE_SOUNDSET");
    int p = g_cor.page;
    if (p == CRP_PLAYERS || p == CRP_JOINED) { g_cor.page = g_cor.memberJob ? CRP_MEMBER : CRP_INVITE; g_cor.sel = g_cor.from; }
    else if (p == CRP_INVITE && !g_cor.def.opts.empty() && CoronaJoined().empty()) { CoronaCancelJob(); g_cor.page = CRP_SETTINGS; g_cor.sel = 0; }
    else if (p == CRP_READY && CoronaHost() && CoronaJoined().empty()) { g_cor.page = CRP_INVITE; g_cor.sel = 0; }
    else if (p == CRP_SETTINGS || (p == CRP_INVITE && CoronaJoined().empty())) CloseCorona(true);
    else if (CoronaAsk("FM_CSC_QUIT1", "Are you sure you want to quit this Job?")) { if (g_cor.memberJob) CoronaLeave(); else CloseCorona(true); }
}
static void CoronaSelect() {
    if (g_cor.page == CRP_PLAYERS || g_cor.page == CRP_JOINED) {
        if (g_cor.sel >= (int)g_corList.size()) return;
        CorPeer p = g_corList[g_cor.sel];
        std::vector<std::string> in = CoronaJoined();
        bool isIn = std::find(in.begin(), in.end(), p.name) != in.end();
        if (g_cor.page == CRP_PLAYERS && !isIn) {
            Sound("SELECT", "HUD_FREEMODE_SOUNDSET");
            if (g_cor.memberJob) CorSend(p.id, "jiv", g_coop.host + "|" + g_cor.def.title.substr(0, 60) + "|" + g_cor.def.type);
            else { CoronaInvite(p); return; }
            g_cor.invited[p.id] = CIN_SENT;
        } else if (isIn && CoronaHost()) {
            if (!CoronaAsk("", "Are you sure you want to remove this player from the Job?")) return;
            CorSend(p.id, "jik"); g_cor.invited[p.id] = CIN_KICKED;
        }
        return;
    }
    if (g_cor.sel < 0 || g_cor.sel >= (int)g_corActs.size()) return;
    CorAct a = g_corActs[g_cor.sel];
    Sound("SELECT", "HUD_FREEMODE_SOUNDSET");
    switch (a.act) {
    case CA_CONFIRM: g_cor.page = CRP_INVITE; g_cor.sel = 0; CoronaOpenJob(); break;
    case CA_AUTO: { int n = CoronaInviteAll(false); CorFlash(n ? std::to_string(n) + (n == 1 ? " invite sent." : " invites sent.") : "There are no players to invite."); break; }
    case CA_LAST: { int n = CoronaInviteAll(true); CorFlash(n ? std::to_string(n) + (n == 1 ? " invite sent." : " invites sent.") : "The players from your last Job are not in this session."); break; }
    case CA_INVITE: g_cor.from = g_cor.sel; g_cor.page = CRP_PLAYERS; g_cor.sel = 0; break;
    case CA_JOINED: g_cor.from = g_cor.sel; g_cor.page = CRP_JOINED; g_cor.sel = 0; break;
    case CA_PLAY: CoronaPlay(); break;
    case CA_READY: if (CoronaHost() && CoronaJoined().empty()) CoronaLaunch(); else CoronaSetReady(!g_cor.imReady); break;
    default: break;
    }
}
static void CoronaSide(int dir) {
    if (g_cor.page == CRP_PLAYERS || g_cor.page == CRP_JOINED || g_cor.sel >= (int)g_corActs.size()) return;
    CorAct a = g_corActs[g_cor.sel];
    CoronaOpt *o = a.act == CA_OPT ? &g_cor.def.opts[a.i] : a.act == CA_MINE && !g_cor.imReady ? &g_cor.def.mine[a.i] : nullptr;
    if (o && o->values.size() > 1) {
        o->sel = (o->sel + dir + (int)o->values.size()) % (int)o->values.size();
        if (a.act == CA_OPT && g_cor.def.onChange) g_cor.def.onChange(g_cor.def);
        if (a.act == CA_MINE && g_cor.def.onMine) g_cor.def.onMine(g_cor.def);
    } else if (a.act == CA_MATCH && !g_cor.memberJob) CoronaSetLobby(!g_cor.lobbyType);
    else return;
    Sound("NAV_LEFT_RIGHT", "HUD_FRONTEND_DEFAULT_SOUNDSET");
}
static void CoronaTick() {
    CoronaInviteTick();
    // a member: into the lobby screen while the host's lobby is open; out (to the host) when it starts
    if (!CoronaActive() && g_coop.id && g_coop.status == COOP_LOBBY && !g_coop.hosting && g_coop.host != "you" && !g_mActive)
        if (g_coop.id != g_corLeftJob || Now() - g_corLeftAt > 5000) CoronaMember(g_coop.id, g_coop.kind ? "" : g_coopTitle);
    if (CoronaActive() && g_cor.memberJob && (!g_coop.id || g_coop.id != g_cor.memberJob || g_coop.status != COOP_LOBBY)) {
        bool started = g_coop.id == g_cor.memberJob && g_coop.status == COOP_RUNNING;
        Vec3 at = g_cor.def.at;
        g_lastCrew = CoronaJoined(); g_lastCrew.push_back(g_coop.host);
        if (started && g_cor.def.onMine) g_cor.def.onMine(g_cor.def);
        N(N_DO_SCREEN_FADE_OUT, 400); Wait(450);
        CoronaCarTick(false);
        FeClose();
        CoronaCamera(false);
        g_cor.page = CRP_NONE;
        g_noPauseUntil = Now() + 1200;
        if (started && g_coop.kind == 0 && (at.x != 0.f || at.y != 0.f)) Teleport(at.x + 2.f, at.y + 2.f, at.z, 0.f);   // with the host, like Online's job start
        N(N_DO_SCREEN_FADE_IN, 600);
        if (!started) Notify(FeText("FM_COR_HOSTLEFT", "The leader has left the lobby."));
    }
    if (!CoronaActive()) return;
    for (int c = 0; c < 360; ++c) if (c != 249 && c != 245 && c != 1 && c != 2) N(N_DISABLE_CONTROL_ACTION, 0, c, 1);   // the lobby has the controls (not chat / camera look)
    if (g_cor.page == CRP_RESULTS) {
        CoronaDrawResults();
        if (g_cor.retry && !JobCelebrating() && NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 2, 203))) {   // the same job again, with the same settings
            std::function<void()> retry = g_cor.retry;
            g_cor.page = CRP_NONE; g_cor.after = nullptr; g_cor.retry = nullptr;
            Sound("CONTINUE", "HUD_FRONTEND_DEFAULT_SOUNDSET");
            N(N_DO_SCREEN_FADE_OUT, 400); Wait(450);
            retry();
            N(N_DO_SCREEN_FADE_IN, 600);
            return;
        }
        if (Now() > g_cor.resultsUntil || NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 2, 201))) {
            std::function<void()> after = g_cor.after;
            g_cor.page = CRP_NONE; g_cor.after = nullptr; g_cor.retry = nullptr;
            Sound("CONTINUE", "HUD_FRONTEND_DEFAULT_SOUNDSET");
            if (after) after();
        }
        return;
    }
    N(N_HIDE_HUD_AND_RADAR_THIS_FRAME);
    // the lobby's news: who came, who left; a member asks the host which activity it is; a closed lobby says so again
    std::vector<std::string> in = CoronaJoined();
    std::set<std::string> nowIn(in.begin(), in.end());
    for (auto &n : nowIn) if (!g_cor.was.count(n)) Sound("OTHER_TEXT", "HUD_AWARDS");
    if (CoronaHost()) {
        for (auto &n : g_cor.was) if (!nowIn.count(n)) for (auto &p : CoronaPeers()) if (p.name == n && g_cor.invited[p.id] != CIN_KICKED) g_cor.invited[p.id] = CIN_LEFT;
        for (auto &n : nowIn) if (!g_cor.was.count(n)) for (auto &p : CoronaPeers()) if (p.name == n) g_cor.invited[p.id] = CIN_NONE;
        if (g_cor.jobOpen && g_coop.id && !g_cor.lobbyType && Now() - g_cor.closedAt > 10000) { g_cor.closedAt = Now(); CorSend(0, "jic", "1"); }
        if (nowIn != g_cor.was && g_cor.page == CRP_READY && !in.empty()) CorSend(0, "jig", std::to_string(std::max(5, (g_cor.readyUntil - Now()) / 1000)));   // someone late: to the same page
    } else if (g_cor.def.key.empty() && Now() - g_cor.helloAt > 2000) { g_cor.helloAt = Now(); CorSend(0, "jih", CorMe()); }
    g_cor.was = nowIn;
    if (g_cor.page == CRP_READY && CoronaHost() && !in.empty()) {   // everyone ready, or the time is up
        bool all = g_cor.imReady;
        for (auto &n : in) if (!g_cor.ready.count(n)) all = false;
        if (all && !g_cor.launchAt) g_cor.launchAt = Now() + 1000;
        if (!all) g_cor.launchAt = 0;
        if ((g_cor.launchAt && Now() > g_cor.launchAt) || Now() > g_cor.readyUntil) { CoronaLaunch(); return; }
    }
    CoronaCarTick(g_cor.page == CRP_READY);
    FeView v = CoronaView();
    if (!FeShow(v)) {
        if (!g_fe.filled && Now() - g_cor.openedAt > 12000 && Now() - g_fe.asked > 6000) { Log("corona: the lobby menu did not open"); Notify("~r~The lobby could not open. Try again."); if (g_cor.memberJob) CoronaLeave(); else CloseCorona(true); }
        return;
    }
    g_cor.openedAt = Now();
    if (g_fe.sel != g_cor.sel) g_cor.sel = g_fe.sel;
    FeInput inp = FeRead();
    if (inp.move) {
        int n = v.page == FEP_INVITE ? (int)g_corList.size() : (int)v.rows.size();
        if (n > 1) { g_cor.sel = (g_cor.sel + inp.move + n) % n; FeHighlight(g_cor.sel); Sound("NAV_UP_DOWN", "HUD_FRONTEND_DEFAULT_SOUNDSET"); }
    }
    if (inp.side) CoronaSide(inp.side);
    if (inp.select) CoronaSelect();
    else if (inp.back) CoronaBack();
}
