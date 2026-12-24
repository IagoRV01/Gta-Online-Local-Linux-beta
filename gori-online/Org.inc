// ---------------------------------------------------------------- organisations, as in GTA Online: register as a boss (SecuroServ VIP, or CEO
// with an Executive Office; President of a Motorcycle Club with a Clubhouse), hire the other players of the session, VIP / Club
// Work, challenges and the boss's abilities. am_pi_menu.c's menus with the game's own texts; places out of gb_*.c.
// Nothing here touches the server: the games tell each other with player messages ("or*", Buzzer.inc hands them over):
//   ors kind|boss|name|colour|role|looking   what each player is (to all, when it changes and every 10 s; boss 0 = the sender)
//   ori kind|name|colour|members  invite      ora accept     orw kind|name|colour  welcome      ork dismissed   orq I leave   ord disbanded
//   orr role                      a role      ort x|y|z|text the boss's objective ("" = the work is over)      orm pay|rp|name   its share
//   orn text                      told to the rest of the session      orc type|seconds|x|y|z  a challenge      oru score
enum { ORG_NONE, ORG_VIP, ORG_CEO, ORG_MC };
enum { OM_REG = 1240, OM_SECURO, OM_MC, OM_HIRE, OM_MANAGE, OM_WORK, OM_CHAL, OM_ABIL, OM_VEHS, OM_TAKE, OM_ASSET, OM_MEMBERS, OM_CONTRACTS, OM_BIKES };
struct OrgPlayer { int kind = 0; unsigned boss = 0; std::string name; int colour = -1, role = 0; bool looking = false; int at = 0, ghost = 0; };
struct OrgInvite { unsigned from; std::string who, name; int kind, colour, members, at; };
static std::map<unsigned, OrgPlayer> g_orgs;                 // the other players
static std::vector<OrgInvite> g_orgInv;
static std::vector<std::pair<unsigned, int>> g_orgMine;      // as a boss: the members and their role
static struct { int kind = 0, colour = -1, role = 0, wageAt = 0, sentAt = 0; unsigned boss = 0; std::string name, sent, bossName; bool looking = false;
                int ghostUntil = 0, bribeUntil = 0, abilityAt[8] = {}; } g_org;
static int g_orgBst = 0;                                      // Bull Shark until then
static std::string BuzzMyName();
static struct { bool on = false; Vec3 at{}; std::string text; int blip = 0; } g_orgObj;      // a member: the boss's work
static std::map<std::string, int> g_orgNext;                 // work -> when it can be done again
static int g_orgHire = 0, g_orgRole = 0;
static const char *ORG_ROLE[6] = {"PI_BIK_P", "PI_BIK_V", "PI_BIK_R", "PI_BIK_S", "PI_BIK_E", "PI_BIK_PR"};

static std::string OrL(const char *label, const std::string &other) { std::string t = Label(label); return t.empty() || t == label ? other : t; }
static bool OrgBoss() { return g_org.kind && !g_org.boss; }
static bool OrgIsMc() { return g_org.kind == ORG_MC; }
static int OrgHud(int colour) { return colour < 0 ? 1 : 192 + colour % 15; }      // HUD_COLOUR of a gang: 192..206
static std::string OrgClean(std::string s) { s.erase(std::remove_if(s.begin(), s.end(), [](char c) { return c == '|' || c == '~' || (unsigned char)c < 32; }), s.end()); return s.substr(0, 40); }
static bool OrgOwns(int type) { for (auto &o : g_props) { int i = FindProp(o); if (i >= 0 && PROPS[i].type == type) return true; } return false; }
static std::string OrgWho(unsigned id) { for (auto &p : PlayersHere()) if (p.first == id) return p.second; return "A player"; }
static void OrgSend(unsigned to, const char *kind, const std::string &t = "-") { if (LO().sendPlayerMessage) LO().sendPlayerMessage(to, kind, t.c_str()); }
static void OrgTell(const char *kind, const std::string &t = "-") {               // to everyone in our organisation
    if (OrgBoss()) { for (auto &m : g_orgMine) OrgSend(m.first, kind, t); return; }
    for (auto &p : g_orgs) if (p.first == g_org.boss || (p.second.boss && p.second.boss == g_org.boss)) OrgSend(p.first, kind, t);
}
static void OrgRivals(const std::string &t) {                                     // to the rest of the session
    for (auto &p : PlayersHere()) { bool ours = false; for (auto &m : g_orgMine) ours |= m.first == p.first; if (!ours) OrgSend(p.first, "orn", t); }
}
static int OrgRivalBosses() { int n = 0; for (auto &p : g_orgs) if (p.second.kind && !p.second.boss && p.first != g_org.boss) ++n; return n; }
static void OrgPublish(bool now = false) {
    std::string s = std::to_string(g_org.kind) + "|" + std::to_string(g_org.boss) + "|" + g_org.name + "|" + std::to_string(g_org.colour) + "|" + std::to_string(g_org.role) + "|" + (g_org.looking ? "1" : "0");
    if (!now && s == g_org.sent && Now() - g_org.sentAt < 10000) return;
    g_org.sent = s; g_org.sentAt = Now();
    OrgSend(0, "ors", s);
}
// the colours: every player's blip and row in the player list (the client draws them)
static void OrgPaint() {
    if (!LO().setPlayerOrg) return;
    static std::map<unsigned, std::string> drawn;
    auto put = [](unsigned id, int kind, int colour, int role, bool boss, const std::string &name, bool ghost = false) {
        int hud = (kind ? OrgHud(colour) : 0) | (ghost ? 0x1000 : 0), tag = !kind ? 0 : kind == ORG_MC ? (boss ? 22 : role == 1 ? 23 : role == 2 ? 24 : role == 3 ? 25 : role == 4 ? 26 : 27) : boss ? 19 : 0;
        std::string s = std::to_string(hud) + "/" + std::to_string(tag) + "/" + name;
        if (drawn[id] == s) return;
        drawn[id] = s; LO().setPlayerOrg(id, hud, tag, kind ? name.c_str() : "");
    };
    put(0, g_org.kind, g_org.colour, g_org.role, OrgBoss(), g_org.name);
    for (auto &p : g_orgs) put(p.first, p.second.kind, p.second.colour, p.second.role, !p.second.boss, p.second.name, p.second.ghost > Now() && p.second.name != g_org.name);
}
static int OrgFreeColour() {
    for (int c = 0; c < 15; ++c) { bool used = false; for (auto &p : g_orgs) used |= p.second.kind && p.second.colour == c; if (!used) return c; }
    return 0;
}
static void OrgClear() {
    RemoveBlip(g_orgObj.blip); g_orgObj = {};
    g_org.kind = g_org.role = 0; g_org.boss = 0; g_org.colour = -1; g_org.name.clear(); g_org.bossName.clear(); g_orgMine.clear();
    if (g_org.ghostUntil) { g_org.ghostUntil = 0; }
    if (g_org.bribeUntil) { g_org.bribeUntil = 0; N(N_SET_MAX_WANTED_LEVEL, 5); }
    OrgPublish(true); OrgPaint();
}
static void OrgHelp(const char *label, const char *other) { Help(OrL(label, other)); }
static bool OrgRegister(int kind) {      // ORG_VIP becomes ORG_CEO when you own an Executive Office
    if (g_org.kind) return false;
    if (InActivity()) { Notify("~r~Finish or quit your current job first."); return false; }
    if (kind != ORG_MC) kind = OrgOwns(T_OFFICE) ? ORG_CEO : ORG_VIP;
    if (kind == ORG_MC && !OrgOwns(T_CLUB)) { Notify("You need a ~b~Clubhouse~s~ to start a Motorcycle Club. They are for sale at Maze Bank Foreclosures."); return false; }
    if (kind == ORG_VIP && (BankBalance() >= 0 ? BankBalance() : (long long)GetCash()) < 50000) { Notify("You need ~g~$50,000~s~ in your bank account to register as a VIP."); return false; }
    if (g_passive) TogglePassive();
    std::string &keep = kind == ORG_MC ? g_orgMcName : g_orgCeoName;
    if (keep.empty()) keep = OrgClean(BuzzMyName()) + (kind == ORG_MC ? "'s MC" : "'s Organization");
    g_org.kind = kind; g_org.boss = 0; g_org.role = 5; g_org.colour = OrgFreeColour(); g_org.name = keep; g_org.looking = false; g_org.wageAt = Now();
    g_orgMine.clear(); g_orgInv.clear();
    Shard(kind == ORG_MC ? "~y~MOTORCYCLE CLUB" : "~y~ORGANIZATION", kind == ORG_MC ? "You are now President of " + g_org.name : std::string("You are now a ") + (kind == ORG_CEO ? "CEO" : "VIP") + " of " + g_org.name);
    OrgHelp(kind == ORG_MC ? "FM_GB_INTRO_MC" : kind == ORG_CEO ? "FMBOSSINTROHC" : "FM_BOSSINTROH", "You are registered as a Boss. Open the Interaction Menu to hire other players and access your benefits.");
    Log("org: registered as %d, \"%s\", colour %d", kind, g_org.name.c_str(), g_org.colour);
    OrgPublish(true); OrgPaint(); Save();
    return true;
}
static void OrgLeave() {
    if (!g_org.kind) return;
    bool boss = OrgBoss(), mc = OrgIsMc(); int kind = g_org.kind;
    if (g_mActive && g_m.freemode) FailMission("You are no longer in the Organization.");
    if (boss) OrgTell("ord"); else OrgSend(g_org.boss, "orq");
    Shard(boss && mc ? "~r~" + OrL("GB_DISBAND", "DISBANDED") : "~r~" + (boss ? std::string("RETIRED") : OrL("GB_QUIT", "YOU QUIT")),
          boss ? OrL(mc ? "GB_NOPRES" : kind == ORG_CEO ? "GB_NOLONGERC" : "GB_NOLONGER", "You are no longer a Boss") : "You left " + g_org.name);
    Log("org: left"); OrgClear();
}
// a boss's work asked for by someone who is not one: Online offers to register on the spot
static bool OrgNeed(int kind) {
    if (!YouActive()) return true;       // no organisations offline
    if (OrgBoss()) return kind != ORG_MC || OrgIsMc() ? true : (Notify("This is Club Work: retire from SecuroServ and start a Motorcycle Club."), false);
    if (g_org.kind) { Notify("Only your ~b~boss~s~ can start this work."); return false; }
    int k = kind == ORG_MC ? ORG_MC : OrgOwns(T_OFFICE) ? ORG_CEO : ORG_VIP;
    return CoronaAsk(k == ORG_MC ? "" : k == ORG_CEO ? "PIM_MAGW0AC" : "PIM_MAGW0A", "Are you sure you want to register as a Motorcycle Club President? Passive Mode is disabled when playing as a President.") && OrgRegister(k);
}
static bool OrgNeedAny() { return OrgBoss() || OrgNeed(OrgOwns(T_OFFICE) || !OrgOwns(T_CLUB) ? ORG_CEO : ORG_MC); }

// ---- the boss's work for the members (called by the mission engine for freemode work)
static void OrgWorkText(const Vec3 &p, const std::string &text) {
    static std::string last; static Vec3 at{};
    if (text == last && Dist(p, at) < 15.f) return;
    last = text; at = p;
    if (!OrgBoss() || g_orgMine.empty()) return;
    char b[64]; std::snprintf(b, sizeof b, "%.1f|%.1f|%.1f|", p.x, p.y, p.z);
    OrgTell("ort", b + text.substr(0, 140));
}
static void OrgWorkStart(const std::string &name) {
    if (!OrgBoss()) return;
    OrgRivals(g_org.name + "|" + name);
}
static void OrgWorkEnd(bool passed, const std::string &name, int pay) {
    OrgWorkText(V3(0, 0, 0), "");
    if (passed && OrgBoss() && !g_mAuto) OrgTell("orm", std::to_string(std::max(2500, pay)) + "|500|" + OrgClean(name));
}

// ---- messages
static void OrgMessage(unsigned from, const std::string &kind, const std::string &text) {
    std::vector<std::string> a = Split(text, '|');
    auto I = [&](size_t i) { return i < a.size() ? std::atoi(a[i].c_str()) : 0; };
    auto S = [&](size_t i) { return i < a.size() ? OrgClean(a[i]) : std::string(); };
    if (kind == "ors") {
        bool fresh = !g_orgs.count(from);
        OrgPlayer &p = g_orgs[from];
        p.kind = std::max(0, std::min(3, I(0))); p.boss = (unsigned)I(1); p.name = S(2); p.colour = std::max(-1, std::min(14, I(3))); p.role = std::max(0, std::min(5, I(4))); p.looking = I(5) == 1; p.at = Now();
        if (fresh) OrgPublish(true);
        if (g_org.boss == from && (!p.kind || p.boss)) { Notify("~b~" + g_org.name + "~s~ was disbanded."); OrgClear(); }
    } else if (kind == "ori" && !g_org.kind && I(0) >= 1 && I(0) <= 3) {
        g_orgInv.erase(std::remove_if(g_orgInv.begin(), g_orgInv.end(), [&](const OrgInvite &v) { return v.from == from; }), g_orgInv.end());
        g_orgInv.push_back({from, OrgWho(from), S(1), I(0), I(2), I(3), Now()});
        Notify("~b~" + OrgWho(from) + "~s~: " + (I(0) == ORG_MC ? "Wants you to join " + S(1) + " as a Prospect." : OrL(I(0) == ORG_CEO ? "BA_APP_BODYCT" : "BA_APP_BODY_T", "Wants you to join.")) + " Use the ~b~SecuroServ~s~ app on your phone.");
        Sound("Event_Message_Purple", "GTAO_FM_Events_Soundset");
    } else if (kind == "ora" && OrgBoss()) {
        size_t most = OrgIsMc() ? 7 : 3;
        for (auto &m : g_orgMine) if (m.first == from) return;
        if (g_orgMine.size() >= most) { OrgSend(from, "ord"); return; }
        g_orgMine.push_back({from, 0});
        OrgSend(from, "orw", std::to_string(g_org.kind) + "|" + g_org.name + "|" + std::to_string(g_org.colour));
        Notify("~b~" + OrgWho(from) + "~s~ " + (OrgIsMc() ? "has joined your MC" : g_org.kind == ORG_CEO ? "is now your Associate" : "is now your Bodyguard"));
        Sound("Boss_Message_Orange", "GTAO_Boss_Goons_FM_Soundset");
    } else if (kind == "orw" && !g_org.kind) {
        g_org.kind = std::max(1, std::min(3, I(0))); g_org.boss = from; g_org.name = S(1); g_org.colour = I(2); g_org.role = 0; g_org.looking = false; g_org.wageAt = Now(); g_org.bossName = OrgWho(from);
        g_orgInv.clear();
        if (g_passive) TogglePassive();
        Shard("~y~" + g_org.name, OrgIsMc() ? "You are now a Prospect" : g_org.kind == ORG_CEO ? "You are now an Associate" : "You are now a Bodyguard");
        OrgPublish(true); OrgPaint();
    } else if ((kind == "ork" || kind == "ord") && from == g_org.boss && g_org.kind) {
        Shard(kind == "ork" ? "~r~DISMISSED" : "~r~" + OrL("GB_DISBAND", "DISBANDED"), kind == "ork" ? "You no longer work for " + g_org.name : g_org.name + " is no more"); OrgClear();
    } else if (kind == "orq") {
        for (size_t i = 0; i < g_orgMine.size(); ++i) if (g_orgMine[i].first == from) { g_orgMine.erase(g_orgMine.begin() + i); Notify("~b~" + OrgWho(from) + "~s~ left " + g_org.name + "."); break; }
    } else if (kind == "orr" && from == g_org.boss) {
        g_org.role = std::max(0, std::min(4, I(0))); Notify("You are now ~b~" + OrL(ORG_ROLE[g_org.role], "a Member") + "~s~ of " + g_org.name + "."); OrgPublish(true); OrgPaint();
    } else if (kind == "ort" && from == g_org.boss) {
        if (a.size() < 4 || a[3].empty()) { RemoveBlip(g_orgObj.blip); g_orgObj = {}; return; }
        g_orgObj.on = true; g_orgObj.at = V3((float)std::atof(a[0].c_str()), (float)std::atof(a[1].c_str()), (float)std::atof(a[2].c_str())); g_orgObj.text = a[3];
        if (!g_orgObj.blip) { g_orgObj.blip = CoordBlip(g_orgObj.at, 1, 5, "Objective", false); N(N_SET_BLIP_ROUTE, g_orgObj.blip, 1); }
        else N(N_SET_BLIP_COORDS, g_orgObj.blip, g_orgObj.at.x, g_orgObj.at.y, g_orgObj.at.z);
    } else if (kind == "orm" && from == g_org.boss) {   // our share, at most what Online's work pays a goon
        int pay = std::max(0, std::min(50000, I(0))), rp = std::max(0, std::min(1000, I(1)));
        AddCash(pay); GiveRP(rp, nullptr); Shard("~g~WORK COMPLETE", S(2) + ": you earned " + Money(pay));
    } else if (kind == "orh") {       // that player's organisation is ghosted
        for (auto &p : g_orgs) if (p.first == from || p.second.boss == from) p.second.ghost = Now() + std::min(180, I(0)) * 1000;
    } else if (kind == "orl" && from == g_org.boss) { g_org.name = S(0); OrgPublish(true); OrgPaint();
    } else if (kind == "oro" && from == g_org.boss) { g_org.colour = std::max(0, std::min(14, I(0))); OrgPublish(true); OrgPaint();
    } else if (kind == "orb" && from == g_org.boss) {
        g_org.bribeUntil = Now() + std::min(180, I(0)) * 1000; N(N_CLEAR_PLAYER_WANTED_LEVEL, Player()); N(N_SET_MAX_WANTED_LEVEL, 0); Notify("Your boss bribed the authorities.");
    } else if (kind == "orn") {
        if (S(1).empty()) return;
        Notify("~b~" + S(0) + "~s~ have started ~y~" + S(1) + "~s~. Stop them to earn cash and RP."); Sound("Event_Start_Text", "GTAO_FM_Events_Soundset");
    } else if (kind == "orc" && from == g_org.boss) { void OrgChalStart(int, int, Vec3, unsigned); OrgChalStart(I(0), I(1), V3((float)I(2), (float)I(3), (float)I(4)), from); }
    else if (kind == "oru") { void OrgChalScore(unsigned, int); OrgChalScore(from, I(0)); }
}

// ---- challenges: everyone plays, the scores go round, the best one when the time is up wins
enum { CH_WANTED, CH_RACE, CH_AUTOS, CH_MISCHIEF, CH_WHEELIE, CH_TARGETS };
struct ChalDef { const char *label, *name, *help, *helpText, *unit; int seconds; bool mc; };
static const ChalDef CHALS[] = {
    {"PIM_MAGM601", "Most Wanted", "PIM_MAGH251", "Compete to survive a Wanted Level until the time runs out.", "s", 600, false},
    {"PIM_MAGM607", "Point to Point", "PIM_MAGH257", "Compete in a race across Los Santos and Blaine County.", "", 900, false},
    {"PIM_MAGM608", "Auto Buyout", "PIM_MAGH258", "Compete to steal and deliver the most high-end vehicles within the time limit.", "$", 900, false},
    {"PI_BIK_13_3", "Criminal Mischief", "PI_BIK_13_3_H", "Compete against your MC to annoy the most cops while riding a motorcycle.", "", 600, true},
    {"PI_BIK_13_4", "Wheelie Rider", "PI_BIK_13_4_H", "Compete against your MC to pop the longest wheelie.", "m", 300, true},
    {"PI_BIK_13_2", "Search and Destroy", "PI_BIK_13_2_H", "Compete against your MC to find and assassinate the most targets.", "", 600, true}};
static struct { int type = -1, ends = 0, mine = 0, sent = -1, sentAt = 0, blip = 0, last = 0, car = 0; float wheel = 0, acc = 0; Vec3 to{}; int target = 0, tblip = 0; std::set<int> cars; std::map<unsigned, int> score; } g_ch;
static bool g_chSolo = false;    // a test: without members
static std::string ChalShow(int v) { const char *u = CHALS[g_ch.type].unit; return g_ch.type == CH_RACE ? (v ? "FINISHED" : "-") : *u == '$' ? Money(v) : std::to_string(v) + u; }
static void ChalClear() { RemoveBlip(g_ch.blip); RemoveBlip(g_ch.tblip); if (g_ch.target) ForgetEntity(g_ch.target); g_ch = {}; }
void OrgChalStart(int type, int seconds, Vec3 to, unsigned) {
    if (type < 0 || type > CH_TARGETS) return;
    ChalClear();
    g_ch.type = type; g_ch.ends = Now() + std::max(60, std::min(1200, seconds)) * 1000; g_ch.to = to; g_ch.last = Now();
    if (type == CH_RACE || type == CH_AUTOS) { g_ch.blip = CoordBlip(to, type == CH_RACE ? 38 : 1, 5, type == CH_RACE ? "Finish" : "Drop-off", false); N(N_SET_BLIP_ROUTE, g_ch.blip, type == CH_RACE); }
    Shard("~y~" + OrL(CHALS[type].label, CHALS[type].name), OrL(CHALS[type].help, CHALS[type].helpText));
    Log("org: challenge %s", CHALS[type].name);
}
void OrgChalScore(unsigned from, int score) { if (g_ch.type >= 0) g_ch.score[from] = std::max(0, std::min(100000000, score)); }
static void ChalEnd() {
    std::vector<std::pair<int, std::string>> all = {{g_ch.mine, ""}};
    for (auto &s : g_ch.score) all.push_back({s.second, OrgWho(s.first)});
    std::stable_sort(all.begin(), all.end(), [](auto &x, auto &y) { return x.first > y.first; });
    bool won = all[0].second.empty() && g_ch.mine > 0;
    std::string best = all[0].first > 0 ? (won ? std::string("You won with ") : all[0].second + " won with ") + ChalShow(all[0].first) : "Nobody scored";
    Shard(won ? "~g~" + OrL("GB_WINNER", "WINNER") : "~r~CHALLENGE OVER", best);
    Log("org: challenge over, mine %d, won %d", g_ch.mine, (int)won);
    if (!g_chSolo) { if (won) { AddCash(10000); GiveRP(1000, nullptr); } else if (g_ch.mine > 0) { AddCash(2500); GiveRP(400, nullptr); } }
    ChalClear();
}
static void ChalTick() {
    if (g_ch.type < 0) return;
    if (!g_org.kind) { ChalClear(); return; }
    int me = Me(), now = Now(); float dt = std::min(200, now - g_ch.last) / 1000.f; g_ch.last = now;
    Vec3 mp = Pos(me); int v = InAnyVehicle() ? MyVehicle() : 0;
    bool bike = v && N<int>(N_GET_VEHICLE_CLASS, v) == 8, driving = v && N<int>(N_GET_PED_IN_VEHICLE_SEAT, v, -1, 0) == me;
    int stars = N<int>(N_GET_PLAYER_WANTED_LEVEL, Player());
    std::string goal;
    switch (g_ch.type) {
    case CH_WANTED: goal = "Gain a ~r~Wanted Level~s~ and keep it."; if (stars && !Dead(me)) g_ch.acc += dt; g_ch.mine = (int)g_ch.acc; break;
    case CH_RACE:
        goal = "Race to the ~y~finish~s~.";
        if (Dist2(mp, g_ch.to) < 150.f) Marker(g_ch.to, 240, 200, 80);
        if (!g_ch.mine && Dist2(mp, g_ch.to) < 12.f) { g_ch.mine = 1 + (g_ch.ends - now); g_ch.ends = std::min(g_ch.ends, now + 1500); }
        break;
    case CH_AUTOS:
        goal = driving && !g_ch.cars.count(v) && v != g_personal ? "Deliver the vehicle to the ~y~drop-off~s~." : "Steal a ~b~high-end vehicle~s~.";
        if (driving && v != g_personal && !g_ch.cars.count(v) && Dist2(mp, g_ch.to) < 60.f) {
            Marker(g_ch.to, 240, 200, 80);
            if (Dist2(mp, g_ch.to) < 8.f && N<float>(N_GET_ENTITY_SPEED, v) < 3.f) {
                g_ch.cars.insert(v); int worth = 2000; uint32_t mh = (uint32_t)N<int>(N_GET_ENTITY_MODEL, v); auto cc = g_catByHash.find(mh); if (cc != g_catByHash.end()) worth = std::max(2000, g_cat[cc->second].price / 10); g_ch.mine += worth;
                N(N_TASK_LEAVE_VEHICLE, me, v, 0); Sound("PICK_UP", "HUD_FRONTEND_DEFAULT_SOUNDSET");
            }
        }
        break;
    case CH_MISCHIEF: goal = bike ? "Annoy the ~r~cops~s~ while riding." : "Get on a ~b~motorcycle~s~."; if (bike && stars) g_ch.acc += dt * stars; g_ch.mine = (int)g_ch.acc; break;
    case CH_WHEELIE: {
        goal = bike ? "Pop the longest ~y~wheelie~s~." : "Get on a ~b~motorcycle~s~.";
        bool up = bike && driving && N<float>(N_GET_ENTITY_PITCH, v) > 18.f && !NB(N<int>(N_IS_ENTITY_IN_AIR, v)) && N<float>(N_GET_ENTITY_SPEED, v) > 3.f;
        g_ch.wheel = up ? g_ch.wheel + N<float>(N_GET_ENTITY_SPEED, v) * dt : 0.f; g_ch.mine = std::max(g_ch.mine, (int)g_ch.wheel);
        if (up) RaceBar(2, "WHEELIE", std::to_string((int)g_ch.wheel) + "m", false);
        break;
    }
    case CH_TARGETS:
        goal = "Find and assassinate the ~r~target~s~.";
        if (g_ch.target && (!Exists(g_ch.target) || Dead(g_ch.target))) { if (Exists(g_ch.target) && N<int>(N_GET_PED_SOURCE_OF_DEATH, g_ch.target)) ++g_ch.mine; RemoveBlip(g_ch.tblip); ForgetEntity(g_ch.target); }
        if (!g_ch.target) {
            float a = Rand(628) / 100.f, r = 150.f + Rand(200); Vec3 n{}, s{};
            if (NB(N<int>(N_GET_CLOSEST_VEHICLE_NODE, mp.x + std::cos(a) * r, mp.y + std::sin(a) * r, mp.z, &n, 1, 3.f, 0.f)) && NB(N<int>(N_GET_SAFE_COORD_FOR_PED, n.x, n.y, n.z, 1, &s, 16)) && LoadModel(Joaat("g_m_y_lost_01"))) {
                HostileGroup();
                g_ch.target = N<int>(N_CREATE_PED, 4, Joaat("g_m_y_lost_01"), s.x, s.y, s.z + 1.f, (float)Rand(360), 0, 0);
                if (g_ch.target) { N(N_SET_ENTITY_AS_MISSION_ENTITY, g_ch.target, 1, 1); N(N_GIVE_WEAPON_TO_PED, g_ch.target, Joaat("weapon_pistol"), 200, 0, 0); N(N_SET_PED_RELATIONSHIP_GROUP_HASH, g_ch.target, g_hostile);
                    N(N_TASK_WANDER_STANDARD, g_ch.target, 10.f, 10); g_ch.tblip = AddBlip(g_ch.target, 432, 1, "Target"); }
            }
        }
        break;
    }
    if (!g_mActive) DrawObjective(goal);
    int left = std::max(0, (g_ch.ends - now) / 1000); char b[24]; std::snprintf(b, sizeof b, "%s%02d:%02d", left < 30 ? "~r~" : "", left / 60, left % 60);
    int top = 0; std::string who; for (auto &s : g_ch.score) if (s.second > top) { top = s.second; who = OrgWho(s.first); }
    RaceBar(0, "TIME", b, false); RaceBar(1, "YOUR SCORE", ChalShow(g_ch.mine), false);
    if (!who.empty() && g_ch.type != CH_WHEELIE) RaceBar(2, who, ChalShow(top), false);
    if (g_ch.mine != g_ch.sent && now - g_ch.sentAt > 1500) { g_ch.sent = g_ch.mine; g_ch.sentAt = now; OrgTell("oru", std::to_string(g_ch.mine)); }
    if (g_ch.type == CH_RACE && top) g_ch.ends = std::min(g_ch.ends, now + 1500);
    if (now >= g_ch.ends) ChalEnd();
}
static void OrgChallenge(int type) {
    if (g_orgMine.empty() && !g_chSolo) { OrgHelp(OrgIsMc() ? "PIM_CR_UNA_0" : g_org.kind == ORG_CEO ? "PIM_MAGHX02C" : "PIM_MAGHX02", "Hire some players first."); return; }
    if (g_mActive || g_ch.type >= 0) { Notify("~r~Finish your current work first."); return; }
    Vec3 to = PickSpot(DROPS), mp = Pos(Me());
    for (int k = 0; k < 30 && (Dist2(to, mp) < 1200.f || Dist2(to, mp) > 6000.f); ++k) to = PickSpot(DROPS);
    char b[80]; std::snprintf(b, sizeof b, "%d|%d|%d|%d|%d", type, CHALS[type].seconds, (int)to.x, (int)to.y, (int)to.z);
    OrgTell("orc", b); OrgChalStart(type, CHALS[type].seconds, to, 0);
}

// ---- the work
static void OrgStart(const char *label, const char *name, Mission &m, int pay, int rp, int minutes, int coolMinutes) {
    std::string key = name, shown = OrL(label, name);
    m.name = shown; m.freemode = true; m.timeLimitMs = minutes * 60000; m.coopPay = pay / 2;
    m.onSuccess = [key, shown, pay, rp, coolMinutes] {
        g_orgNext[key] = Now() + coolMinutes * 60000;
        AddCash(pay); GiveRP(rp, nullptr); Save(); Shard("~g~WORK COMPLETE", shown + ": you earned " + Money(pay));
    };
    m.onFail = [key] { g_orgNext[key] = Now() + 60000; };
    CloseMenu(); StartMission(m);
}
struct HeadSpot { float x, y, z; bool car; };
static const HeadSpot HEAD_CITY[] = {{-106.8f, 331.6f, 111.7f, false}, {-1193.4f, -218.9f, 36.9f, false}, {-1646.6f, -1102.8f, 12.0f, false}, {1171.3f, -398.4f, 70.6f, false}, {929.1f, -1255.1f, 24.5f, false},
    {883.0f, -2166.2f, 31.3f, false}, {-110.3f, -2705.6f, 5.0f, false}, {-520.2f, 164.0f, 70.1f, false}, {-591.8f, -1765.8f, 22.2f, false}, {306.2f, -1000.8f, 28.3f, false},
    {533.2f, -136.3f, 58.7f, true}, {774.9f, -1329.7f, 25.2f, true}, {999.0f, -3054.1f, 4.9f, true}, {329.8f, -1750.9f, 28.3f, true}, {-1000.2f, -2098.1f, 11.3f, true},
    {-712.6f, -880.1f, 22.6f, true}, {-1482.5f, -498.5f, 31.8f, true}, {-1357.3f, 579.7f, 130.5f, true}, {-555.6f, 55.1f, 48.3f, true}, {-84.2f, -1024.1f, 27.2f, true}};
static const HeadSpot HEAD_COUNTRY[] = {{1447.3f, 3750.2f, 30.9f, false}, {-52.1f, 1953.1f, 189.2f, false}, {2002.5f, 4978.5f, 40.6f, false}, {2939.4f, 4623.8f, 47.7f, false}, {519.5f, 3105.5f, 39.5f, false},
    {-1601.3f, 3078.8f, 31.6f, false}, {1470.1f, 6550.7f, 13.9f, false}, {2339.7f, 2569.6f, 46.7f, false}, {-1600.3f, 5204.9f, 3.3f, false},
    {1514.5f, 1730.1f, 108.9f, true}, {2028.3f, 3444.5f, 43.0f, true}, {392.8f, 3588.6f, 32.3f, true}, {201.0f, 2351.4f, 72.5f, true}, {-742.3f, 5537.7f, 32.5f, true}, {1586.3f, 6445.4f, 24.1f, true}, {2574.8f, 5086.1f, 43.7f, true}};
struct HeadTarget { Vec3 at; bool car; int ped = 0, veh = 0, blip = 0; bool dead = false; };
static std::vector<HeadTarget> g_head;
static void HeadClear() { for (auto &t : g_head) { RemoveBlip(t.blip); if (t.ped) ForgetEntity(t.ped); if (t.veh) ForgetEntity(t.veh); } g_head.clear(); }
static int HeadTick() {          // every target at once, in any order: two with their guards, two on the move
    int left = 0; Vec3 mp = Pos(Me()); float best = 1e9f; Vec3 goal = mp;
    for (auto &t : g_head) {
        if (t.dead) continue;
        ++left;
        float d = Dist2(mp, t.ped && Exists(t.ped) ? Pos(t.ped) : t.at);
        if (d < best) { best = d; goal = t.ped && Exists(t.ped) ? Pos(t.ped) : t.at; }
        if (g_mAuto && best == d) { if (!t.ped) N(N_SET_ENTITY_COORDS_NO_OFFSET, Me(), t.at.x + 30.f, t.at.y, t.at.z + 1.f, 0, 0, 0); else N(N_SET_ENTITY_HEALTH, t.ped, 0, 0, 0); }
        if (!t.ped && d < 220.f) {
            uint32_t pm = Joaat(t.car ? "g_m_m_chicold_01" : "g_m_m_armboss_01"), gm = Joaat("g_m_y_korean_01"), cm = Joaat("schafter2");
            if (!LoadModel(pm) || !LoadModel(gm) || (t.car && !LoadModel(cm))) continue;
            HostileGroup();
            if (t.car) {
                Vec3 n = t.at; float h = 0.f; N<int>(N_GET_CLOSEST_VEHICLE_NODE_WITH_HEADING, t.at.x, t.at.y, t.at.z, &n, &h, 1, 3.f, 0.f);
                t.veh = N<int>(N_CREATE_VEHICLE, cm, n.x, n.y, n.z, h, 0, 0, 0);
                if (t.veh) { N(N_SET_ENTITY_AS_MISSION_ENTITY, t.veh, 1, 1); t.ped = N<int>(N_CREATE_PED_INSIDE_VEHICLE, t.veh, 4, pm, -1, 0, 0); if (t.ped) N(N_TASK_VEHICLE_DRIVE_WANDER, t.ped, t.veh, 16.f, 786603); }
            } else {
                t.ped = SpawnEnemy(pm, Joaat("weapon_pistol50"), t.at.x, t.at.y, t.at.z + 1.f);
                for (int k = 0; k < 3; ++k) SpawnEnemy(gm, Joaat("weapon_microsmg"), t.at.x + (float)(k * 2 - 2), t.at.y + 2.f, t.at.z + 1.f);
            }
            if (!t.ped) continue;
            N(N_SET_ENTITY_AS_MISSION_ENTITY, t.ped, 1, 1); N(N_SET_PED_RELATIONSHIP_GROUP_HASH, t.ped, g_hostile);
            RemoveBlip(t.blip); t.blip = AddBlip(t.ped, 432, 1, "Target");
        }
        if (t.ped && (!Exists(t.ped) || Dead(t.ped))) { t.dead = true; RemoveBlip(t.blip); Sound("PICK_UP", "HUD_FRONTEND_DEFAULT_SOUNDSET"); --left; }
    }
    RaceBar(1, "TARGETS REMAINING", std::to_string(left), false);
    OrgWorkText(goal, "Take out the ~r~targets~s~.");
    return left ? 0 : 1;
}
static Step Custom(const std::string &text, std::function<int()> tick) { Step s; s.type = S_CUSTOM; s.text = text; s.tick = std::move(tick); s.indoors = true; s.pos = Pos(Me()); return s; }
static void WorkHeadhunter() {
    HeadClear();
    bool city = Pos(Me()).y < 1200.f; const HeadSpot *S = city ? HEAD_CITY : HEAD_COUNTRY; int n = city ? 20 : 16, first = city ? 10 : 9;
    std::set<int> pick;
    while (pick.size() < 2) pick.insert(Rand(first));
    while (pick.size() < 4) pick.insert(first + Rand(n - first));
    Mission m;
    Step s = Custom("Take out the ~r~targets~s~.", HeadTick);
    s.onStart = [pick, S] { for (int i : pick) { HeadTarget t; t.at = V3(S[i].x, S[i].y, S[i].z); t.car = S[i].car; t.blip = CoordBlip(t.at, 432, 1, "Target", false); g_head.push_back(t); } };
    m.steps.push_back(s); m.onCleanup = HeadClear;
    OrgStart("PIM_EXEC201", "Headhunter", m, 24000, 1500, 15, 5);
}
static const float SIGHT[][3] = {{959.5f, -1673.8f, 29.1f}, {711.4f, -1230.6f, 25.6f}, {282.5f, -217.3f, 62.5f}, {388.7f, -356.2f, 47.0f}, {1112.4f, -645.8f, 55.8f}, {175.7f, 557.4f, 179.1f}, {1061.7f, 214.7f, 84.0f}, {768.5f, 1279.5f, 359.3f},
    {2590.5f, 486.7f, 107.7f}, {1169.6f, -1382.5f, 33.8f}, {1590.3f, -1691.8f, 87.1f}, {857.7f, -2497.1f, 27.3f}, {1292.7f, -3097.1f, 4.9f}, {590.4f, -2902.5f, 5.2f}, {491.6f, -2122.4f, 4.9f}, {210.1f, -937.7f, 23.1f}, {483.5f, -1480.0f, 28.3f},
    {-884.6f, -2477.6f, 13.0f}, {-81.4f, -2707.4f, 5.4f}, {-777.4f, 20.6f, 39.7f}, {-1096.0f, -323.2f, 36.8f}, {-822.9f, -1222.9f, 6.4f}, {-590.9f, -911.0f, 22.9f}, {-110.8f, 356.4f, 111.7f}, {-331.0f, -1314.6f, 30.5f}, {-255.1f, -1543.1f, 30.9f},
    {-1659.0f, 235.4f, 61.4f}, {-3276.4f, 967.6f, 7.4f}, {-1997.7f, -257.6f, 28.1f}, {-388.9f, -2282.7f, 6.6f}, {-1048.6f, -1120.2f, 1.2f}, {-287.6f, 11.2f, 53.8f}, {-1585.6f, 2084.2f, 71.3f}, {-685.7f, 5794.2f, 16.3f}, {-329.5f, 6150.0f, 31.3f},
    {-800.5f, 5392.4f, 33.5f}, {-59.0f, 4416.6f, 55.9f}, {-31.2f, 1953.4f, 189.2f}, {163.8f, 6654.3f, 30.6f}, {59.1f, 6310.8f, 30.4f}, {722.0f, 2314.5f, 49.4f}, {377.0f, 2628.4f, 43.6f}, {2446.8f, 4963.8f, 45.6f}, {2467.8f, 4080.6f, 37.1f},
    {1648.7f, 3811.4f, 37.7f}, {2014.2f, 4721.4f, 40.6f}, {2661.9f, 3467.1f, 54.8f}, {2930.1f, 4623.0f, 47.7f}, {1989.1f, 3781.6f, 31.2f}, {1230.1f, 2742.6f, 37.0f}, {2545.2f, 2588.2f, 36.9f}, {260.4f, 3180.4f, 41.7f}};
static void WorkSightseer() {
    Mission m; Vec3 mp = Pos(Me()); std::vector<int> used;
    for (int k = 0; k < 3; ++k) {
        int i = 0; for (int t = 0; t < 60; ++t) { i = Rand((int)(sizeof SIGHT / sizeof *SIGHT)); Vec3 p = V3(SIGHT[i][0], SIGHT[i][1], SIGHT[i][2]); if (std::find(used.begin(), used.end(), i) == used.end() && Dist2(p, mp) > 500.f && Dist2(p, mp) < 3200.f) break; }
        used.push_back(i); mp = V3(SIGHT[i][0], SIGHT[i][1], SIGHT[i][2]);
        m.steps.push_back(Custom(OrL("GB_SGHT_HCK", "Use the Sightseer app to find the next package."), [] {
            if (g_mAuto) return 1;
            if (!InAnyVehicle() || N<float>(N_GET_ENTITY_SPEED, MyVehicle()) < 1.f) { Help("Press ~INPUT_CONTEXT~ to use the Sightseer app."); if (JustPressed(51)) HackStart(); } else Help("Stop to use the Sightseer app.");
            return 0; }));
        Step p = Pickup(OrL("GB_SGHT_RETP", "Retrieve the ~g~package~s~."), mp, 1, "prop_security_case_01"); p.chasers = k; m.steps.push_back(p);
    }
    OrgStart("PIM_MAGM210", "Sightseer", m, 25000, 1500, 20, 10);
}
static const float TAKE_DROPS[][3] = {{-3172.1f, 1110.7f, 19.8f}, {872.9f, 2863.3f, 55.8f}, {2308.7f, 4886.4f, 40.8f}, {1209.8f, 1859.1f, 77.9f}, {-1928.5f, 2061.4f, 139.8f}, {-3020.8f, 84.6f, 10.7f}, {-1041.6f, 797.0f, 166.3f}, {690.2f, 602.2f, 127.9f}, {1530.1f, 1727.6f, 108.9f}, {783.2f, 1278.7f, 359.3f}, {-1796.6f, 407.2f, 112.4f}};
static void WorkTakeover(int w) {
    static const struct { const char *go, *goText, *who, *whoText, *model, *weapon; Vec3 at; } W[4] = {
        {"GB_ASLT_GO0", "the ~y~Altruist Camp", "GB_ASLT_CUL", "The Cult Leader has the ~r~briefcase. ~s~Take it from him.", "a_m_o_acult_01", "weapon_pumpshotgun", V3(-1166.8f, 4925.4f, 222.0f)},
        {"GB_ASLT_GO1", "~y~Fort Zancudo", "GB_AST_RETV", "Steal the ~b~Rhino ~s~and deliver it to the drop-off.", "s_m_y_marine_01", "weapon_carbinerifle", V3(-2117.1f, 3292.9f, 31.8f)},
        {"GB_ASLT_GO2", "~y~LSIA", "GB_ASLT_AIR", "The courier has the ~r~briefcase. ~s~Take it from him.", "s_m_m_highsec_01", "weapon_smg", V3(-1301.9f, -3396.5f, 12.9f)},
        {"GB_ASLT_GO3", "the ~y~Merryweather Base", "GB_ASLT_MER", "Merryweather Security has the ~r~briefcase. ~s~Take it from them.", "s_m_y_blackops_01", "weapon_carbinerifle", V3(567.0f, -3125.8f, 17.8f)}};
    auto &x = W[w]; Mission m; Vec3 drop = PickSpot(TAKE_DROPS);
    for (int k = 0; k < 20 && Dist2(drop, x.at) < 1500.f; ++k) drop = PickSpot(TAKE_DROPS);
    Step g = Goto("Go to " + OrL(x.go, x.goText) + "~s~.", x.at, 60.f); g.indoors = true; m.steps.push_back(g);
    if (w == 1) {
        Step s = Steal(OrL(x.who, x.whoText), x.at, 150.f, "rhino"); s.indoors = true; s.wanted = 3; m.steps.push_back(Enemies(s, 8, x.model, x.weapon));
        m.steps.push_back(Deliver(OrL("GB_AST_DROPV", "Deliver the Rhino to the ~y~drop-off."), drop));
    } else {
        m.steps.push_back(Enemies(Custom(OrL(x.who, x.whoText), [] { return g_enemiesUp ? 1 : 0; }), 9, x.model, x.weapon)); m.steps.back().pos = x.at;
        Step p = Pickup(OrL("GB_AST_RETP", "Collect the ~g~briefcase ~s~and deliver it to the drop-off."), x.at, 1, "prop_security_case_01"); p.indoors = true; m.steps.push_back(p);
        Step d = Deliver(OrL("GB_AST_DROP", "Deliver the briefcase to the ~y~drop-off."), drop, false); d.chasers = 2; d.wanted = w == 3 || w == 0 ? 2 : 0; d.snapRoad = true; m.steps.push_back(d);
    }
    OrgStart("PIM_MAGM206", "Hostile Takeover", m, 25000, 1500, 20, 10);
}
static void WorkAsset(int s) {
    static const struct { const char *label, *name; Vec3 a; float h; const char *cars[2]; } PS[6] = {
        {"GB_BB_PS0", "Vespucci Police Station", V3(-1039.6f, -855.4f, 3.9f), 60.f, {"dominator", "gauntlet"}}, {"GB_BB_PS1", "La Mesa Police Station", V3(861.3f, -1357.7f, 25.1f), 90.f, {"feltzer2", "surano"}},
        {"GB_BB_PS2", "Mission Row Police Station", V3(471.2f, -1024.2f, 27.2f), 275.f, {"buffalo2", "fusilade"}}, {"GB_BB_PS3", "Vinewood Hills Police Station", V3(530.4f, -29.6f, 69.6f), 210.f, {"stinger", "monroe"}},
        {"GB_BB_PS4", "Sandy Shores Police Station", V3(1867.2f, 3694.7f, 32.7f), 210.f, {"blazer3", "blazer"}}, {"GB_BB_PS5", "Paleto Bay Police Station", V3(-451.4f, 5998.3f, 30.3f), 45.f, {"hexer", "daemon"}}};
    static const float D[][3] = {{1685.7f, 6436.0f, 31.4f}, {255.4f, -3057.4f, 4.8f}, {-1576.5f, 5159.8f, 18.8f}, {-965.1f, -2072.7f, 8.4f}, {756.7f, 4179.8f, 39.7f}, {-1209.3f, -1305.6f, 3.7f}};
    auto &p = PS[s]; Mission m; Vec3 d = PickSpot(D);
    for (int k = 0; k < 20 && Dist2(d, p.a) < 1200.f; ++k) d = PickSpot(D);
    std::string go = OrL("GB_BB_GT_GOTO", ""); size_t at = go.find("~a~");
    Step g = Goto(at == std::string::npos ? std::string("Go to ~y~") + p.name + "~s~." : go.replace(at, 3, OrL(p.label, p.name)), p.a, 45.f); g.indoors = true; m.steps.push_back(g);
    Step st = Steal(OrL("GB_BB_GT_STEAL1", "Steal the ~b~vehicle."), p.a, p.h, p.cars[Rand(2)]); st.indoors = true; m.steps.push_back(Enemies(st, 3, "s_m_y_cop_01", "weapon_pistol"));
    Step e = Escape(OrL("GB_BB_COPS", "Lose the Cops.")); e.wanted = 3; e.needMissionVehicle = true; m.steps.push_back(e);
    m.steps.push_back(Deliver(OrL("GB_BB_GT_UDLVR", "Deliver the vehicle to the ~y~drop-off."), d));
    OrgStart("PIM_MAGM207", "Asset Recovery", m, 25000, 1500, 20, 10);
}
static void WorkFreight(bool air) {      // Airfreight: a cargo helicopter; Haulage: a truck
    Mission m; Vec3 d = PickSpot(DROPS), at = air ? V3(-1145.9f, -2864.4f, 13.9f) : V3(-513.f, -2205.f, 6.4f);
    for (int k = 0; k < 20 && Dist2(d, at) < 2500.f; ++k) d = PickSpot(DROPS);
    Step g = Steal(air ? "Enter the ~b~cargo helicopter~s~." : "Enter the ~b~truck~s~.", at, air ? 240.f : 320.f, air ? "cargobob2" : "hauler"); g.indoors = air; m.steps.push_back(g);
    if (air) { Step c = Goto("Fly to the ~y~cargo~s~.", V3(1220.f, -2980.f, 6.f), 45.f); c.indoors = true; c.needMissionVehicle = true; m.steps.push_back(c); d = V3(1735.f, 3295.f, 41.2f); }
    Step x = Deliver("Deliver the cargo to the ~y~drop-off~s~.", d); x.chasers = air ? 0 : 3; x.radius = air ? 40.f : 10.f; if (air) { x.snapRoad = false; x.indoors = true; } m.steps.push_back(x);
    OrgStart(air ? "PIM_EXEC202" : "PIM_EXEC203", air ? "Airfreight" : "Haulage", m, 24000, 1500, 20, 10);
}
static const struct SvWork { const char *label, *name, *car, *how; int kind; } SVW[8] = {   // the vehicle warehouse's special vehicles
    {"PIM_IEBW01", "Plowed", "phantom2", "Drive the Phantom Wedge through everything in the way.", 0}, {"PIM_IEBW02", "Fully Loaded", "technical2", "Take the Technical Aqua to a guarded stash.", 1},
    {"PIM_IEBW03", "Amphibious Assault", "blazer5", "Collect the goods with the Blazer Aqua.", 2}, {"PIM_IEBW04", "Transporter", "wastelander", "Move the goods on the Wastelander.", 0},
    {"PIM_IEBW05", "Fortified", "boxville5", "Take the Armored Boxville into a gang's hideout.", 1}, {"PIM_IEBW06", "Velocity", "voltic2", "Deliver with the Rocket Voltic before the time runs out.", 3},
    {"PIM_IEBW07", "Ramped Up", "dune4", "Get through the enemy's cars with the Ramp Buggy.", 0}, {"PIM_IEBW08", "Stockpiling", "ruiner2", "Collect every package with the Ruiner 2000.", 2}};
static int OrgPropOf(int type) { for (auto &o : g_props) { int i = FindProp(o); if (i >= 0 && PROPS[i].type == type) return i; } return -1; }
static void WorkSpecial(int w) {
    int pi = OrgPropOf(T_VEHWARE); if (pi < 0) return;
    auto &x = SVW[w]; Mission m; Vec3 home = PropExt(pi), d = PickSpot(DROPS);
    m.steps.push_back(Steal("Enter the ~b~special vehicle~s~.", home, PROPS[pi].h, x.car));
    if (x.kind == 1) { Vec3 h = PickSpot(HOSTILE_SPOTS); m.steps.push_back(Enemies(Goto("Go to the ~y~stash~s~.", h, 25.f), 8, "g_m_y_mexgoon_01", "weapon_assaultrifle")); m.steps.push_back(KillAll("Take out the ~r~guards~s~.", h, 0, "g_m_y_mexgoon_01", "weapon_assaultrifle"));
        Step p = Pickup("Collect the ~g~goods~s~.", h, 2); m.steps.push_back(p); }
    if (x.kind == 2) for (int k = 0; k < 3; ++k) { Step g = Goto("Go to the ~y~package~s~.", PickSpot(DROPS), 8.f); g.snapRoad = true; g.needMissionVehicle = true; g.chasers = k == 1; m.steps.push_back(g); }
    Step dl = Deliver("Take the special vehicle to the ~y~drop-off~s~.", d); dl.chasers = x.kind == 0 ? 4 : 1; m.steps.push_back(dl);
    OrgStart(x.label, x.name, m, 25000, 1500, x.kind == 3 ? 8 : 20, 10);
}
static void WorkPiracy() {
    const YachtSpot &ys = YACHT_SPOTS[YachtSpotIdx()]; Vec3 y = V3(ys.x, ys.y, ys.z + 4.f); Mission m;
    Step g = Goto("Go to your ~y~Yacht~s~.", y, 30.f); g.indoors = true; m.steps.push_back(g);
    for (int k = 0; k < 3; ++k) m.steps.push_back(KillAll("Defend the Yacht from the ~r~attackers~s~.", y, 5 + k, "g_m_y_mexgoon_01", "weapon_microsmg"));
    OrgStart("PIM_MAGM204", "Piracy Prevention", m, 20000, 1500, 15, 10);
}
static void WorkSearch() {       // Executive Search: stay in the area until the time runs out; standing still shows you
    static const float A[][3] = {{-1976.2f, 4546.3f, 56.0f}, {2306.7f, -400.7f, 86.3f}, {1667.9f, 3710.5f, 33.0f}, {2459.9f, 4827.4f, 34.4f}, {-194.5f, 6316.8f, 30.6f}, {1415.4f, 1819.7f, 102.3f}, {-159.8f, 2713.0f, 54.3f}};
    Vec3 c = PickSpot(A); Mission m; Step g = Goto("Go to the ~y~search area~s~.", c, 120.f); g.indoors = true; m.steps.push_back(g);
    static int in, out, blip; in = out = 0;
    Step s = Custom(OrL("GB_HTB_OT1", "Stay hidden in the search area."), [c] {
        int now = Now(); if (!in) { in = now; out = 0; blip = N<int>(N_ADD_BLIP_FOR_RADIUS, c.x, c.y, c.z, 250.f); N(N_SET_BLIP_COLOUR, blip, 5); N(N_SET_BLIP_ALPHA, blip, 110); }
        if (Dist2(Pos(Me()), c) > 250.f) { if (!out) out = now; Help(OrL("GB_HTB_OT4", "Return to the search area.")); if (now - out > 20000) return -1; } else out = 0;
        int left = std::max(0, 600 - (now - in) / 1000); char b[16]; std::snprintf(b, sizeof b, "%02d:%02d", left / 60, left % 60); RaceBar(1, "SURVIVE", b, false);
        return left && !g_mAuto ? 0 : 1; });
    m.steps.push_back(s); m.onCleanup = [] { RemoveBlip(blip); in = 0; };
    OrgRivals(g_org.name + "|Executive Search in " + std::string("Blaine County"));
    OrgStart("PIM_MAGM212", "Executive Search", m, 22000, 1500, 25, 10);
}
// ---- Club Work and the clubhouse's contracts
static void WorkGround() {       // Stand Your Ground
    Vec3 c = PickSpot(HOSTILE_SPOTS); Mission m; m.steps.push_back(Goto("Go to the ~y~area~s~.", c, 15.f));
    for (int k = 0; k < 4; ++k) m.steps.push_back(KillAll("Defend the ~y~area~s~ from the ~r~rival MC~s~.", c, 5 + k, "g_m_y_lost_01", k > 1 ? "weapon_microsmg" : "weapon_pistol"));
    OrgStart("PI_BIK_6_2", "Stand Your Ground", m, 20000, 1500, 15, 8);
}
static void WorkCaged() {        // Caged In: a circle that moves up and down the airfield and gets smaller
    Vec3 a = V3(1080.f, 3085.f, 40.f), b = V3(1690.f, 3245.f, 41.f); Mission m;
    static int since, out; since = out = 0;
    Step g = Goto("Ride to the ~y~airfield~s~.", a, 40.f); g.indoors = true; m.steps.push_back(g);
    Step s = Custom("Keep your motorcycle inside the ~y~circle~s~.", [a, b] {
        int now = Now(); if (!since) since = now;
        float t = (now - since) / 1000.f, k = std::fabs(std::fmod(t / 45.f, 2.f) - 1.f); k = 1.f - k; float r = std::max(9.f, 40.f - t * 0.13f);
        Vec3 c = V3(a.x + (b.x - a.x) * k, a.y + (b.y - a.y) * k, a.z), mp = Pos(Me());
        N(N_DRAW_MARKER, 1, c.x, c.y, c.z - 3.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, r * 2, r * 2, 6.f, 240, 200, 80, 90, 0, 0, 2, 0, (const char *)nullptr, (const char *)nullptr, 0);
        bool in = Dist2(mp, c) < r && InAnyVehicle() && N<int>(N_GET_VEHICLE_CLASS, MyVehicle()) == 8;
        if (g_mAuto) return 1;
        if (in) out = 0; else { if (!out) out = now; int l = 10 - (now - out) / 1000; RaceBar(2, "~r~GET BACK IN", std::to_string(std::max(0, l)), false); if (l <= 0) return -1; }
        int left = std::max(0, 240 - (int)t); char q[16]; std::snprintf(q, sizeof q, "%02d:%02d", left / 60, left % 60); RaceBar(1, "SURVIVE", q, false);
        return left ? 0 : 1; });
    m.steps.push_back(s); m.onCleanup = [] { since = 0; };
    OrgStart("PI_BIK_6_3", "Caged In", m, 18000, 1200, 12, 8);
}
// Joust: rivals ride at you with bats, three rounds; stay on your motorcycle and knock them off with a melee weapon
static struct { std::vector<int> ped, bike, blip; int round = 0, off = 0; } g_joust;
static void JoustClear() {
    for (int &b : g_joust.blip) RemoveBlip(b);
    for (int &p : g_joust.ped) if (p) ForgetEntity(p);
    for (int &b : g_joust.bike) if (b) ForgetEntity(b);
    g_joust = {};
}
static void WorkJoust() {
    static const float A[][3] = {{1392.9f, 3132.5f, 39.4f}, {-1342.1f, -3041.5f, 12.9f}};
    Vec3 c = Dist2(Pos(Me()), V3(A[0][0], A[0][1], 0)) < Dist2(Pos(Me()), V3(A[1][0], A[1][1], 0)) ? V3(A[0][0], A[0][1], A[0][2]) : V3(A[1][0], A[1][1], A[1][2]);
    Mission m; Step g = Goto(OrL("JST_GOTO", "Ride to the ~y~joust~s~ on a motorcycle."), c, 25.f); g.indoors = true; m.steps.push_back(g);
    Step s = Custom("Knock the ~r~rivals~s~ off their motorcycles.", [c] {
        int me = Me(), alive = 0;
        for (size_t i = 0; i < g_joust.ped.size(); ++i) {
            int p = g_joust.ped[i]; bool down = !Exists(p) || Dead(p) || !NB(N<int>(N_IS_PED_IN_ANY_VEHICLE, p, 0));
            if (g_mAuto && !down) N(N_SET_ENTITY_HEALTH, p, 0, 0, 0);
            if (down) RemoveBlip(g_joust.blip[i]); else ++alive;
        }
        if (!alive) {
            if (g_joust.round == 3) return 1;
            for (int &p : g_joust.ped) if (p) ForgetEntity(p);
            for (int &b : g_joust.bike) if (b) ForgetEntity(b);
            g_joust.ped.clear(); g_joust.bike.clear(); g_joust.blip.clear();
            uint32_t pm = Joaat("g_m_y_lost_01"), bm = Joaat("daemon"), bat = Joaat("weapon_bat");
            if (!LoadModel(pm) || !LoadModel(bm)) return 0;
            ++g_joust.round; HostileGroup(); N(N_GIVE_WEAPON_TO_PED, me, bat, 1, 0, 1);
            for (int k = 0; k < g_joust.round; ++k) {
                float a = (Rand(360) + k * 120) * 0.0174533f, h = 0.f; Vec3 at = V3(c.x + std::cos(a) * 70.f, c.y + std::sin(a) * 70.f, c.z), mp = Pos(me);
                at.z = GroundAt(at.x, at.y, c.z + 15.f, c.z) + 0.6f; h = N<float>(N_GET_HEADING_FROM_VECTOR_2D, mp.x - at.x, mp.y - at.y);
                int b = N<int>(N_CREATE_VEHICLE, bm, at.x, at.y, at.z, h, 0, 0, 0); if (!b) continue;
                N(N_SET_ENTITY_AS_MISSION_ENTITY, b, 1, 1);
                int p = N<int>(N_CREATE_PED_INSIDE_VEHICLE, b, 4, pm, -1, 0, 0); if (!p) { ForgetEntity(b); continue; }
                N(N_SET_ENTITY_AS_MISSION_ENTITY, p, 1, 1); N(N_SET_PED_RELATIONSHIP_GROUP_HASH, p, g_hostile);
                N(N_GIVE_WEAPON_TO_PED, p, bat, 1, 0, 1); N(N_SET_PED_COMBAT_ATTRIBUTES, p, 3, 0);   // never leaves the bike by itself
                N(N_TASK_COMBAT_PED, p, me, 0, 16);
                g_joust.ped.push_back(p); g_joust.bike.push_back(b); g_joust.blip.push_back(AddBlip(p, 1, 1, "Rival"));
            }
            Notify("Round ~y~" + std::to_string(g_joust.round) + "~s~ of 3.");
            return 0;
        }
        bool on = InAnyVehicle() && N<int>(N_GET_VEHICLE_CLASS, MyVehicle()) == 8;
        if (on || g_mAuto) g_joust.off = 0; else { if (!g_joust.off) g_joust.off = Now(); int l = 15 - (Now() - g_joust.off) / 1000; RaceBar(2, "~r~GET ON A MOTORCYCLE", std::to_string(std::max(0, l)), false); if (l <= 0) return -1; }
        RaceBar(1, "ROUND", std::to_string(g_joust.round) + "/3", false);
        return 0; });
    m.steps.push_back(s); m.onCleanup = JoustClear;
    OrgStart("PI_BIK_6_1", "Joust", m, 18000, 1200, 15, 8);
}
static const char *CONTRACTS[][2] = {{"Nine Tenths Of The Law", "Steal a rival MC's motorcycle and bring it to the Clubhouse."}, {"Guns For Hire", "Protect a deal until the job is done."}, {"Jailbreak", "Free a prisoner and take them to safety."},
    {"POW", "Rescue a member held by a rival MC."}, {"By The Pound", "Steal a shipment of weed."}, {"Weapon Of Choice", "Take out a rival MC's crew."}, {"Torched", "Raid a rival's stash and get away."}};
static void WorkContract(int k) {
    int pi = OrgPropOf(T_CLUB); if (pi < 0) return;
    Vec3 home = PropExt(pi), h = PickSpot(HOSTILE_SPOTS); Mission m; const char *lost = "g_m_y_lost_01", *cg = "weapon_sawnoffshotgun";
    if (k == 0) { m.steps.push_back(Enemies(Steal("Steal the ~b~motorcycle~s~.", h, 90.f, Rand(2) ? "sanctus" : "nightblade"), 6, lost, cg)); Step d = Deliver("Take it to the ~y~Clubhouse~s~.", home); d.chasers = 2; m.steps.push_back(d); }
    else if (k == 1) { m.steps.push_back(Goto("Go to the ~y~deal~s~.", h, 20.f)); for (int w = 0; w < 3; ++w) m.steps.push_back(KillAll("Protect the deal from the ~r~attackers~s~.", h, 5 + w, "g_m_y_mexgoon_01", "weapon_microsmg")); }
    else if (k == 2 || k == 3) {
        Vec3 p = k == 2 ? V3(1855.f, 2590.f, 45.7f) : h; Step g = Goto(k == 2 ? "Go to the ~y~prison bus~s~." : "Rescue the ~b~member~s~.", p, 8.f); g.snapFoot = true;
        m.steps.push_back(Enemies(g, 6, k == 2 ? "s_m_m_prisguard_01" : lost, k == 2 ? "weapon_pumpshotgun" : cg));
        Step e = Escape("Lose the ~r~cops~s~."); e.ally = k == 2 ? "s_m_y_prisoner_01" : "g_m_y_lost_02"; e.wanted = k == 2 ? 3 : 1; m.steps.push_back(e); m.steps.push_back(Goto("Take them to the ~y~Clubhouse~s~.", home, 8.f));
    } else if (k == 5) { m.steps.push_back(Enemies(Goto("Go to the ~r~rival MC~s~.", h, 35.f), 9, lost, cg)); m.steps.push_back(KillAll("Take out the ~r~rival MC~s~.", h, 0, lost, cg)); }
    else { m.steps.push_back(Enemies(Pickup(k == 4 ? "Steal the ~g~weed~s~." : "Take the ~g~stash~s~.", h, 3, k == 4 ? "prop_weed_block_01" : "prop_money_bag_01"), 6, lost, cg)); Step d = Deliver("Take it to the ~y~Clubhouse~s~.", home, false); d.chasers = 2; m.steps.push_back(d); }
    OrgStart("", CONTRACTS[k][0], m, 20000 + Rand(8) * 1000, 1500, 20, 5);
}

// ---- abilities and vehicles
static bool OrgAbility(int i, int price, int coolSeconds) {
    if (Now() < g_org.abilityAt[i]) { char b[64]; std::snprintf(b, sizeof b, "Available again in %d s.", (g_org.abilityAt[i] - Now()) / 1000); Notify(b); return false; }
    PayWhat what("SecuroServ"); if (price && !Pay(price)) return false;
    g_org.abilityAt[i] = Now() + coolSeconds * 1000; return true;
}
static void OrgVehicle(const char *model, int price, bool pilot = false) {
    if (InActivity() && !(g_mActive && g_m.freemode)) { Notify("Not available right now."); return; }
    Vec3 mp = Pos(Me()), n = mp; float h = 0.f; bool heli = N<int>(N_GET_VEHICLE_CLASS_FROM_NAME, Joaat(model)) == 15;
    Vec3 f = N<Vec3>(N_GET_ENTITY_FORWARD_VECTOR, Me());
    if (!NB(N<int>(N_GET_CLOSEST_VEHICLE_NODE_WITH_HEADING, mp.x + f.x * 30.f, mp.y + f.y * 30.f, mp.z, &n, &h, 1, 3.f, 0.f)) || Dist(n, mp) > 250.f) { Notify("Your vehicle can't be delivered here."); return; }
    if (N<int>(N_GET_CLOSEST_VEHICLE, n.x, n.y, n.z, heli ? 8.f : 3.f, 0, 70)) { n.x += 6.f; n.y += 6.f; }
    if (!LoadModel(Joaat(model)) || !OrgAbility(6, price, 60)) return;
    int v = N<int>(N_CREATE_VEHICLE, Joaat(model), n.x, n.y, n.z + 0.5f, h, 0, 0, 0); N(N_SET_MODEL_AS_NO_LONGER_NEEDED, Joaat(model));
    if (!v) return;
    N(N_SET_ENTITY_AS_MISSION_ENTITY, v, 1, 1); N<int>(N_SET_VEHICLE_ON_GROUND_PROPERLY, v, 5.f); N(N_SET_VEHICLE_COLOURS, v, 0, 0);
    static int last = 0, blip = 0; RemoveBlip(blip); if (last) ForgetEntity(last);
    last = v; blip = AddBlip(v, heli ? 422 : 225, 3, "Requested Vehicle"); (void)pilot;
    CloseMenu(); Notify("Your vehicle has been delivered ~b~nearby~s~.");
}
static void OrgBribe() {
    if (!OrgAbility(5, 15000, 600)) return;
    g_org.bribeUntil = Now() + 180000; N(N_CLEAR_PLAYER_WANTED_LEVEL, Player()); N(N_SET_MAX_WANTED_LEVEL, 0); OrgTell("orb", "180"); Notify("The authorities will look the other way for 3 minutes.");
}
static void OrgTick() {
    static bool was = false; bool on = YouActive() && LO().sendPlayerMessage;
    if (!on) { if (was && g_org.kind) { ChalClear(); OrgClear(); } was = false; g_orgs.clear(); g_orgInv.clear(); return; }
    was = true;
    static int at = 0;
    if (Now() - at > 1000) {
        at = Now();
        OrgPublish(); OrgPaint();
        auto here = PlayersHere();     // who left the server (players in a job of their own keep their place: 60 s without a word)
        for (auto it = g_orgs.begin(); it != g_orgs.end();) if (Now() - it->second.at > 60000) { unsigned id = it->first; it = g_orgs.erase(it);
            for (size_t i = 0; i < g_orgMine.size(); ++i) if (g_orgMine[i].first == id) { g_orgMine.erase(g_orgMine.begin() + i); break; }
            if (g_org.boss == id) { Notify("~b~" + g_org.name + "~s~: your boss has left."); OrgClear(); } } else ++it;
        g_orgInv.erase(std::remove_if(g_orgInv.begin(), g_orgInv.end(), [](const OrgInvite &v) { return Now() - v.at > 300000; }), g_orgInv.end());
        if (g_org.kind && g_org.boss && Now() - g_org.wageAt > 900000) { g_org.wageAt = Now(); AddCash(5000); Notify("~g~$5,000~s~: your wage from " + g_org.name + "."); }
        // riding in formation with your President: health comes back
        if (OrgIsMc() && InAnyVehicle() && N<int>(N_GET_VEHICLE_CLASS, MyVehicle()) == 8 && N<float>(N_GET_ENTITY_SPEED, MyVehicle()) > 5.f && LO().getPlayerPed) {
            bool formed = false;
            for (auto &p : here) { auto it = g_orgs.find(p.first); if (it == g_orgs.end() || !it->second.kind || it->second.name != g_org.name) continue;
                int q = LO().getPlayerPed(p.first); formed |= q && Exists(q) && NB(N<int>(N_IS_PED_IN_ANY_VEHICLE, q, 0)) && Dist(Pos(q), Pos(Me())) < 15.f; }
            int me = Me(), hp = N<int>(N_GET_ENTITY_HEALTH, me), mx = N<int>(N_GET_ENTITY_MAX_HEALTH, me);
            if (formed && hp < mx) N(N_SET_ENTITY_HEALTH, me, std::min(mx, hp + 3), 0, 0);
        }
    }
    if (g_org.kind && g_passive) TogglePassive();
    if (g_org.bribeUntil && Now() > g_org.bribeUntil) { g_org.bribeUntil = 0; N(N_SET_MAX_WANTED_LEVEL, 5); Notify("The authorities are no longer looking the other way."); }
    if (g_org.ghostUntil && Now() > g_org.ghostUntil) { g_org.ghostUntil = 0; Notify("Your Organization is visible on the map again."); }
    static bool bst = false;
    if ((Now() < g_orgBst) != bst) { bst = !bst; N(N_SET_PLAYER_WEAPON_DAMAGE_MODIFIER, Player(), bst ? 1.5f : 1.f); N(N_SET_PLAYER_WEAPON_DEFENSE_MODIFIER, Player(), bst ? 0.5f : 1.f); }
    if (g_orgObj.on && !g_mActive && !g_menuOpen) DrawObjective(g_orgObj.text);
    ChalTick();
}
static void OrgAccept(size_t i) {
    if (i >= g_orgInv.size() || g_org.kind) return;
    OrgInvite v = g_orgInv[i];
    if (CoronaAsk(v.kind == ORG_MC ? "" : "BA_APP_PASS_W", "Are you sure you want to join this Motorcycle Club? Passive Mode is disabled when playing as a Member.")) OrgSend(v.from, "ora");
    g_orgInv.erase(g_orgInv.begin() + i);
}
// the phone's SecuroServ app: Rockstar's own script draws it, we give it our rows (its view 25: the invites, 26: your organisation)
static void OrgPhoneTick() {
    static bool open = false; static size_t rows = 99; static int sel = 0, openedAt = 0;
    bool run = N<int>(N_GET_NUMBER_OF_THREADS_RUNNING_THE_SCRIPT_WITH_THIS_HASH, Joaat("appMPBossAgency")) > 0;
    uint64_t *movie = GlobalPtr(21630);
    if (!run || !movie) { open = false; rows = 99; return; }
    int mv = (int)(int64_t)*movie; auto str = [](const std::string &t) { N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_PLAYER_NAME_STRING, t.c_str()); }; auto num = [](int v) { N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, v); };
    if (!open) { open = true; rows = 99; sel = 0; Wait(150); openedAt = Now(); }
    if (g_org.kind) {
        if (rows == 1000) return;
        rows = 1000;
        N(N_BEGIN_SCALEFORM_MOVIE_METHOD, mv, "SET_DATA_SLOT"); num(26); num(0); str(g_org.name); str(OrgBoss() ? "You run this Organization. Your work and abilities are in the Interaction Menu." : OrL("BA_APP_NONEG", "You are already a member of this Organization."));
        N(N_BEGIN_TEXT_COMMAND_SCALEFORM_STRING, "CELL_AGBOSSPIC"); N(N_END_TEXT_COMMAND_SCALEFORM_STRING); N(N_END_SCALEFORM_MOVIE_METHOD);
        N(N_BEGIN_SCALEFORM_MOVIE_METHOD, mv, "DISPLAY_VIEW"); num(26); num(0); N(N_END_SCALEFORM_MOVIE_METHOD);
        return;
    }
    if (g_orgInv.empty()) return;        // "No VIP Invites": the script's own
    auto draw = [&] {
        N(N_BEGIN_SCALEFORM_MOVIE_METHOD, mv, "SET_DATA_SLOT_EMPTY"); num(25); N(N_END_SCALEFORM_MOVIE_METHOD);
        for (size_t i = 0; i < g_orgInv.size(); ++i) {
            auto &v = g_orgInv[i];
            N(N_BEGIN_SCALEFORM_MOVIE_METHOD, mv, "SET_DATA_SLOT"); num(25); num((int)i); str(v.who); str(v.kind == ORG_MC ? "Wants you to join " + v.name + "." : OrL(v.kind == ORG_CEO ? "BA_APP_BODYCT" : "BA_APP_BODY_T", "Wants you to join."));
            num(-1); num(OrgHud(v.colour)); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_BOOL, 1); N(N_END_SCALEFORM_MOVIE_METHOD);
        }
        N(N_BEGIN_SCALEFORM_MOVIE_METHOD, mv, "DISPLAY_VIEW"); num(25); num(sel); N(N_END_SCALEFORM_MOVIE_METHOD);
    };
    if (rows != g_orgInv.size()) { rows = g_orgInv.size(); sel = 0; draw(); }
    int d = PadJust(187) || PadJust(173) ? 1 : PadJust(188) || PadJust(172) ? -1 : 0;
    if (d) { sel = (sel + d + (int)rows) % (int)rows; draw(); }
    if (Now() - openedAt > 500 && (PadJust(201) || PadJust(176))) { size_t i = (size_t)sel; PhoneAway("appMPBossAgency"); OrgAccept(i); }
}

// ---- the menus
static std::string OrgAgain(const char *name) { auto it = g_orgNext.find(name); int s = it == g_orgNext.end() ? 0 : (it->second - Now()) / 1000; return s > 0 ? std::to_string(s / 60) + ":" + (s % 60 < 10 ? "0" : "") + std::to_string(s % 60) : ""; }
static std::string OrgInvitable(int i) { return i == 0 ? "All Players" : i == 1 ? "Looking for Work" : ""; }
static void OrgMainRow(std::vector<Item> &items) {        // the interaction menu's first page
    if (!YouActive() || !LO().sendPlayerMessage) return;
    if (!g_org.kind) items.push_back({OrL("PIM_REGBOSS", "Register as a Boss"), ">", OrL("PIM_REGMAGHELP", "Become a Boss."), [] { Open((MenuId)OM_REG); }});
    else if (OrgIsMc()) items.push_back({OrgBoss() ? OrL("PI_BIK_MCP", "Motorcycle Club President") : OrL("PI_BIK_MC", "Motorcycle Club"), ">", g_org.name, [] { Open((MenuId)OM_MC); }});
    else items.push_back({OrL(OrgBoss() ? (g_org.kind == ORG_CEO ? "PIM_MAGBC" : "PIM_MAGB") : g_org.kind == ORG_CEO ? "PIM_MAGGC" : "PIM_MAGG", "SecuroServ"), ">", g_org.name, [] { Open((MenuId)OM_SECURO); }});
}
static void OrgRename() {
    bool mc = OrgIsMc(); CloseMenu(); Wait(200);
    N(N_DISPLAY_ONSCREEN_KEYBOARD, 0, "FMMC_KEY_TIP8", "", g_org.name.c_str(), "", "", "", 30);
    while (true) { for (int c = 0; c < 360; ++c) N(N_DISABLE_CONTROL_ACTION, 0, c, 1); int st = N<int>(N_UPDATE_ONSCREEN_KEYBOARD);
        if (st == 1) { const char *r = N<const char *>(N_GET_ONSCREEN_KEYBOARD_RESULT); std::string n = OrgClean(r ? r : ""); if (!n.empty()) { g_org.name = n; (mc ? g_orgMcName : g_orgCeoName) = n; Save(); OrgPublish(true); OrgPaint();
            for (auto &m : g_orgMine) OrgSend(m.first, "orl", n); Notify("Your " + std::string(mc ? "Motorcycle Club" : "Organization") + " is now called ~b~" + n + "~s~."); } }
        if (st) break; Wait(0); }
    g_noPauseUntil = Now() + 1200;
}
static bool OrgMenu(const Frame &f, std::string &title, std::string &sub, std::vector<Item> &items) {
    int id = (int)f.id; if (id < OM_REG || id > OM_BIKES) return false;
    title = "Interaction Menu"; bool boss = OrgBoss(), mc = OrgIsMc(), ceo = g_org.kind == ORG_CEO;
    auto grey = [&](const std::string &label, const std::string &why) { items.push_back({"~c~" + label, "", why, [why] { Notify(why); }}); };
    auto work = [&](const char *label, const char *name, const char *help, const char *helpText, std::function<void()> go, bool can = true, const std::string &why = "") {
        std::string l = OrL(label, name), again = OrgAgain(name);
        if (!can) grey(l, why); else if (!again.empty()) items.push_back({"~c~" + l, again, "Available again in " + again + ".", [] { Sound("ERROR", "HUD_FRONTEND_DEFAULT_SOUNDSET"); }});
        else items.push_back({l, "", OrL(help, helpText), std::move(go)});
    };
    if (!g_org.kind && id != OM_REG) { while (!g_stack.empty() && (int)g_stack.back().id >= OM_REG && (int)g_stack.back().id <= OM_BIKES) g_stack.pop_back(); if (g_stack.empty()) CloseMenu(); items.push_back({"-", "", "", nullptr}); return true; }
    switch (id) {
    case OM_REG:
        sub = OrL("PIM_REGBOSSTIT", "REGISTER AS A BOSS");
        if (g_org.kind) { items.push_back({g_org.name, "", "You are registered.", [] { CloseMenu(); }}); break; }
        ceo = OrgOwns(T_OFFICE);
        items.push_back({OrL(ceo ? "PIM_MAGBC" : "PIM_MAGB", "SecuroServ"), "", OrL(ceo ? "PIM_MAGH0AC" : "PIM_MAGH0A", "Become a VIP of your own Organization and hire other players as Bodyguards."), [] { CloseMenu(); OrgNeed(ORG_VIP); }});
        items.push_back({OrL("PI_BIK_MCP", "Motorcycle Club President"), "", OrL("PIM_REGBIKEHELP", "Become a President of your own Motorcycle Club and invite other players as Members."), [] { CloseMenu(); OrgNeed(ORG_MC); }});
        items.push_back({OrL("PIM_MAGM0D", "Looking for Work"), OrL(g_org.looking ? "PIM_DHIGH1" : "PIM_DHIGH0", ""), OrL("PIM_MAGH0D", "Set yourself as available to join an Organization."), [] { g_org.looking = !g_org.looking; OrgPublish(true); }});
        for (size_t i = 0; i < g_orgInv.size(); ++i) items.push_back({"Join " + g_orgInv[i].name, g_orgInv[i].who, g_orgInv[i].who + " wants you in their " + (g_orgInv[i].kind == ORG_MC ? "Motorcycle Club." : "Organization."), [i] { CloseMenu(); OrgAccept(i); }});
        break;
    case OM_SECURO:
        sub = OrL(boss ? (ceo ? "PIM_MAGBTC" : "PIM_MAGBT") : ceo ? "PIM_MAGGTC" : "PIM_MAGGT", "SECUROSERV");
        if (!boss) {
            items.push_back({OrL(ceo ? "PIM_MAGM8C" : "PIM_MAGM8", "Vehicles"), ">", OrL(ceo ? "PIM_MAGH8C" : "PIM_MAGH8", "Use a selection of abilities provided by your boss."), [] { Open((MenuId)OM_VEHS); }});
            items.push_back({OrL("PIM_MAGM3", "Leave SecuroServ Protection Detail"), "", OrL(ceo ? "PIM_MAGH3C" : "PIM_MAGH3", "Stop working for the boss."), [] { CloseMenu(); OrgLeave(); }});
            break;
        }
        items.push_back({OrL(ceo ? "PIM_MAGM100C" : "PIM_MAGM100", "Hire"), ">", "Hire other players of the session.", [] { Open((MenuId)OM_HIRE); }});
        items.push_back({OrL("PIM_MAGM1", "Management"), ">", OrL(ceo ? "PIM_MAGH1C" : "PIM_MAGH1", "Name your Organization, or dismiss someone."), [] { Open((MenuId)OM_MANAGE); }});
        if (g_mActive || g_ch.type >= 0) grey(OrL("PIM_MAGM2", "VIP Work"), "Finish your current work first."); else items.push_back({OrL("PIM_MAGM2", "VIP Work"), ">", OrL("PIM_MAGH2", "Choose some criminal work."), [] { Open((MenuId)OM_WORK); }});
        if (g_orgMine.empty() && !g_chSolo) grey(OrL("PIM_MAGM205", "VIP Challenges"), OrL(ceo ? "PIM_MAGHX02C" : "PIM_MAGHX02", "Hire some first.")); else items.push_back({OrL("PIM_MAGM205", "VIP Challenges"), ">", OrL("PIM_MAGH205", "Challenge your people."), [] { Open((MenuId)OM_CHAL); }});
        items.push_back({OrL(ceo ? "PIM_MAGM4C" : "PIM_MAGM4", "Abilities"), ">", OrL("PIM_MAGH4", "Use a selection of abilities."), [] { Open((MenuId)OM_ABIL); }});
        items.push_back({OrL(ceo ? "PIM_EXEC4C" : "PIM_EXEC4", "Vehicles"), ">", "Request a vehicle.", [] { Open((MenuId)OM_VEHS); }});
        items.push_back({OrL("PIM_MAGM0B", "Retire"), "", OrL(ceo ? "PIM_MAGH0BC" : "PIM_MAGH0B", "End the contract."), [ceo] { CloseMenu(); if (CoronaAsk(ceo ? "PIM_MAGW0BC" : "PIM_MAGW0B", "")) OrgLeave(); }});
        break;
    case OM_MC:
        sub = OrL(boss ? "PI_BIK_1_T" : g_org.role == 1 ? "PI_BIK_2_T" : g_org.role == 2 ? "PI_BIK_4_T" : g_org.role == 3 ? "PI_BIK_3_T" : g_org.role == 4 ? "PI_BIK_14_T" : "PI_BIK_5_T", "MOTORCYCLE CLUB");
        if (Exists(g_personal)) items.push_back({OrL("PI_PV_RTRN", "Return Vehicle to storage"), "", "Send your vehicle back to its garage.", [] { StorePersonal(true); }});
        items.push_back({OrL("PI_BIK_RM", "Request Motorcycle"), ">", OrL("PI_BIK_RM_H", "Call in one of your owned Motorcycles."), [] { Open((MenuId)OM_BIKES); }});
        if (boss) {
            items.push_back({OrL("PI_BIK_1_0", "Find Prospects"), ">", OrL("PI_BIK_1_0_H", "Invite players to join your Motorcycle Club."), [] { Open((MenuId)OM_HIRE); }});
            items.push_back({OrL("PI_BIK_1_1", "Management"), ">", OrL("PI_BIK_1_1_H", "Assign Member roles."), [] { Open((MenuId)OM_MANAGE); }});
            items.push_back({OrL("PI_BIK_1_2", "Club Work"), ">", OrL("PI_BIK_1_2_H", "Select a Job for your Motorcycle Club."), [] { Open((MenuId)OM_WORK); }});
            if (g_inside >= 0 && PROPS[g_inside].type == T_CLUB) items.push_back({"Clubhouse Contracts", ">", "The jobs on your Clubhouse's planning table.", [] { Open((MenuId)OM_CONTRACTS); }}); else grey("Clubhouse Contracts", "Go to the planning table in your Clubhouse.");
            items.push_back({OrL("PI_BIK_1_5", "Club Challenges"), ">", OrL("PI_BIK_1_5_H", "Set a Challenge for your Motorcycle Club."), [] { Open((MenuId)OM_CHAL); }});
            items.push_back({OrL("PI_BIK_1_4", "Disband"), "", OrL("PI_BIK_1_4_H", "Disband your Motorcycle Club and retire all Members."), [] { CloseMenu(); if (CoronaAsk("PI_BIK_1_4_W", "")) OrgLeave(); }});
        } else {
            if (g_org.role) items.push_back({OrL("PI_BIK_ABLTY", "Abilities"), ">", OrL("PI_BIK_ABLTY_H", "Access a range of abilities unique to your role within the MC."), [] { Open((MenuId)OM_ABIL); }});
            items.push_back({OrL("PI_BIK_AB", "Abandon"), "", OrL("PI_BIK_AB_H", "Go nomad and abandon your Motorcycle Club."), [] { CloseMenu(); if (CoronaAsk("PI_BIK_AB_W", "")) OrgLeave(); }});
        }
        break;
    case OM_HIRE: {
        sub = mc ? OrL("PI_BIK_1_0_T", "FIND PROSPECTS") : OrL(ceo ? "PIM_MAGHGTC" : "PIM_MAGHGT", "HIRE");
        std::vector<std::pair<unsigned, std::string>> free;
        for (auto &p : PlayersHere()) { auto it = g_orgs.find(p.first); if (it != g_orgs.end() && !it->second.kind) free.push_back(p); }
        std::string inv = std::to_string(g_org.kind) + "|" + g_org.name + "|" + std::to_string(g_org.colour) + "|" + std::to_string(g_orgMine.size());
        if (free.empty()) { items.push_back({"No players available", "", OrL(ceo ? "GB_TICKCNONE" : "GB_TICK_NONE", "There are no players available."), nullptr}); break; }
        int n = 2 + (int)free.size(); g_orgHire = (g_orgHire % n + n) % n;
        std::string who = g_orgHire < 2 ? OrgInvitable(g_orgHire) : free[g_orgHire - 2].second;
        items.push_back({OrL("PIM_MAGM103", "Offer to"), "< " + who + " >", "Choose who gets the offer.", [free, inv, who] {
            int sent = 0;
            for (size_t i = 0; i < free.size(); ++i) if (g_orgHire == 0 || (g_orgHire == 1 && g_orgs[free[i].first].looking) || g_orgHire == (int)i + 2) { OrgSend(free[i].first, "ori", inv); ++sent; }
            Notify(sent ? "Your offer was sent to ~b~" + who + "~s~." : "There are no players looking for work."); }, nullptr, [](int d) { g_orgHire += d; }});
        break;
    }
    case OM_MANAGE:
        sub = OrL(mc ? "PI_BIK_1_1_T" : "PIM_MAGMGT", "MANAGEMENT");
        items.push_back({OrL(mc ? "PI_BIK_8_0" : "PIM_MAGMORG", "Name"), g_org.name, "Rename it.", [] { OrgRename(); }});
        items.push_back({"Color", "", "Change the color on the map.", [] { for (int k = 1; k < 15; ++k) { int c = (g_org.colour + k) % 15; bool used = false; for (auto &p : g_orgs) used |= p.second.kind && p.second.colour == c && p.second.name != g_org.name; if (!used) { g_org.colour = c; break; } } OrgPublish(true); OrgPaint(); for (auto &m : g_orgMine) OrgSend(m.first, "oro", std::to_string(g_org.colour)); }});
        if (g_orgMine.empty()) items.push_back({OrL(mc ? "" : ceo ? "PIM_MAGM101C" : "PIM_MAGM101", mc ? "No Members" : "No one works for you"), "", "", nullptr});
        for (auto &m : g_orgMine) { unsigned who = m.first; items.push_back({OrgWho(who), mc ? OrL(ORG_ROLE[m.second], "Member") + " >" : ">", "Manage this player.", [who] { Open((MenuId)OM_MEMBERS, (int)who); }}); }
        break;
    case OM_MEMBERS: {
        unsigned who = (unsigned)f.param; sub = OrgWho(who); size_t at = 99; for (size_t i = 0; i < g_orgMine.size(); ++i) if (g_orgMine[i].first == who) at = i;
        if (at == 99) { items.push_back({"This player left", "", "", nullptr}); break; }
        if (mc) items.push_back({"Role", "< " + OrL(ORG_ROLE[g_orgMine[at].second], "Prospect") + " >", "Set this Member's role in the club.", nullptr, nullptr, [at, who](int d) { if (at < g_orgMine.size()) { g_orgMine[at].second = (g_orgMine[at].second + d + 5) % 5; OrgSend(who, "orr", std::to_string(g_orgMine[at].second)); } }});
        items.push_back({OrL("PIM_GB_SACK", "Dismiss"), "", "Dismissing lets them go easy.", [who, at] { OrgSend(who, "ork"); if (at < g_orgMine.size()) g_orgMine.erase(g_orgMine.begin() + at); if (g_stack.size() > 1) g_stack.pop_back(); }});
        break;
    }
    case OM_WORK:
        if (mc) {
            sub = OrL("PI_BIK_1_2_T", "CLUB WORK"); bool dm = CoopAvailable() && !PlayersHere().empty();
            work("PI_BIK_6_0", "Deathmatch", "PI_BIK_6_0_H", "Challenge an Organization or Motorcycle Club to a team deathmatch.", [] { Open((MenuId)DM_LIST); }, dm, "There are no other players to fight.");
            work("PI_BIK_6_1", "Joust", "PI_BIK_6_1_H", "Knock the rivals off their motorcycles.", [] { WorkJoust(); });
            work("PI_BIK_6_2", "Stand Your Ground", "PI_BIK_6_2_H", "Defend an area until the time runs out.", [] { WorkGround(); });
            work("PI_BIK_6_3", "Caged In", "PI_BIK_6_3_H", "Keep your motorcycle within the moving circle as it gradually gets smaller.", [] { WorkCaged(); });
            break;
        }
        sub = OrL("PIM_MAGBWT", "VIP WORK");
        for (int i = 0; i < 8; ++i) work(SVW[i].label, SVW[i].name, "", SVW[i].how, [i] { WorkSpecial(i); }, OrgOwns(T_VEHWARE), "You need a Vehicle Warehouse and its special vehicles for this work.");
        work("PIM_EXEC201", "Headhunter", "", "Take out the targets before the time runs out.", [] { WorkHeadhunter(); });
        work("PIM_EXEC202", "Airfreight", "", "Move cargo by air to the drop-off.", [] { WorkFreight(true); });
        work("PIM_EXEC203", "Haulage", "", "Drive a truck of goods to the drop-off.", [] { WorkFreight(false); });
        work("PIM_MAGM206", "Hostile Takeover", "PIM_MAGH206", "Retrieve a package from a high security area and deliver it to the drop-off location.", [] { Open((MenuId)OM_TAKE); });
        work("PIM_MAGM207", "Asset Recovery", "PIM_MAGH207", "Steal one or more vehicles from a Police Station and deliver them to the drop-off location.", [] { Open((MenuId)OM_ASSET); });
        work("PIM_MAGM201", "Executive Deathmatch", "PIM_MAGH201", "Declare war on a rival CEO or VIP.", [] { Open((MenuId)DM_LIST); }, OrgRivalBosses() > 0, "There is no rival Organization in the session.");
        work("PIM_MAGM212", "Executive Search", "PIM_MAGH212", "Hide in an area of the map and survive until the time runs out.", [] { WorkSearch(); });
        work("PIM_MAGM210", "Sightseer", "PIM_MAGH210", "Hack the system to reveal packages to collect across Los Santos and Blaine County.", [] { WorkSightseer(); });
        work("PIM_MAGM204", "Piracy Prevention", "PIM_MAGH204", "Defend your Yacht from capture until the time runs out.", [] { WorkPiracy(); }, YachtOwned(), "You need a Yacht for this work.");
        break;
    case OM_TAKE: {
        sub = OrL("PIM_MAGASLT", "HOSTILE TAKEOVER"); static const char *L[4][2] = {{"PIM_MAGM206_0", "Altruist Camp"}, {"PIM_MAGM206_1", "Fort Zancudo"}, {"PIM_MAGM206_2", "LSIA"}, {"PIM_MAGM206_4", "Merryweather Base"}};
        for (int i = 0; i < 4; ++i) items.push_back({OrL(L[i][0], L[i][1]), "", OrL("PIM_MAGH000", "Start this VIP Work."), [i] { WorkTakeover(i); }});
        break;
    }
    case OM_ASSET: {
        sub = OrL("PIM_MAGBSTT", "ASSET RECOVERY"); static const char *L[6] = {"Vespucci Police Station", "La Mesa Police Station", "Mission Row Police Station", "Vinewood Hills Police Station", "Sandy Shores Police Station", "Paleto Bay Police Station"};
        for (int i = 0; i < 6; ++i) items.push_back({OrL(("GB_BB_PS" + std::to_string(i)).c_str(), L[i]), "", OrL("PIM_MAGH000", "Start this VIP Work."), [i] { WorkAsset(i); }});
        break;
    }
    case OM_CONTRACTS:
        sub = "CLUBHOUSE CONTRACTS";
        for (int k = 0; k < 3; ++k) { int c = (int)((EpochNow() / 3600 * 3 + k) % (int)(sizeof CONTRACTS / sizeof *CONTRACTS)); work("", CONTRACTS[c][0], "", CONTRACTS[c][1], [c] { WorkContract(c); }); }   // three on the table, others every hour
        break;
    case OM_CHAL:
        sub = OrL(mc ? "PI_BIK_1_5_T" : "PIM_MAGCHL", "CHALLENGES");
        for (int i = 0; i <= CH_TARGETS; ++i) if (CHALS[i].mc == mc) items.push_back({OrL(CHALS[i].label, CHALS[i].name), "", OrL(CHALS[i].help, CHALS[i].helpText), [i] { CloseMenu(); OrgChallenge(i); }});
        break;
    case OM_ABIL:
        sub = mc ? "ABILITIES" : OrL(ceo ? "PIM_MAGBDTC" : "PIM_MAGBDT", "ABILITIES");
        if (!mc && ceo) items.push_back({OrL("MPCT_PA_YAH0", "Request Luxury Helicopter"), Money(5000), "Your office's helicopter, close to you.", [] { OrgVehicle("supervolito", 5000); }});
        if (!mc) items.push_back({OrL("PIM_MAGM400", "Drop Bull Shark"), Money(1000), OrL("PIM_MAGH400L", "Drop Bull Shark Testosterone."), [] { if (OrgAbility(1, 1000, 120)) { g_orgBst = Now() + 60000; N(N_SET_ENTITY_HEALTH, Me(), N<int>(N_GET_ENTITY_MAX_HEALTH, Me()), 0, 0); Notify("Bull Shark Testosterone: more damage dealt and less taken for one minute."); } }});
        if (!mc || g_org.role == 3 || g_org.role == 1) items.push_back({OrL("PIM_MAGM401", "Drop Ammo"), Money(1000), OrL("PIM_MAGH401L", "Drop an ammo package."), [] { if (OrgAbility(2, 1000, 60)) { uint32_t w = 0; N<int>(N_GET_CURRENT_PED_WEAPON, Me(), &w, 1); N(N_ADD_AMMO_TO_PED, Me(), w, 200); Sound("PICK_UP", "HUD_FRONTEND_DEFAULT_SOUNDSET"); } }});
        if (!mc || g_org.role == 4 || g_org.role == 1) items.push_back({OrL("PIM_MAGM402", "Drop Armor"), Money(1500), OrL("PIM_MAGH402L", "Drop a set of armor."), [] { if (OrgAbility(3, 1500, 60)) { N(N_SET_PED_ARMOUR, Me(), 100); Sound("PICK_UP", "HUD_FRONTEND_DEFAULT_SOUNDSET"); } }});
        if (mc && g_org.role == 2) items.push_back({OrL("PI_BIK_4_0", "Request Vehicle"), ">", "Request a vehicle for your Motorcycle Club.", [] { Open((MenuId)OM_VEHS); }});
        if (mc) break;
        items.push_back({OrL("PIM_MAGM405", "Ghost Organization"), Money(12000), OrL("PIM_MAGH405L", "Remove your Organization and Special Cargo blips from the map."), [] { if (OrgAbility(4, 12000, 600)) { g_org.ghostUntil = Now() + 180000; OrgSend(0, "orh", "180"); Notify("Your Organization is off the map for 3 minutes."); } }});
        items.push_back({OrL("PIM_MAGM406", "Bribe Authorities"), Money(15000), OrL("PIM_MAGH406L", "Cops will ignore any crimes your Organization commit and removes any active Wanted Level."), [] { OrgBribe(); }});
        break;
    case OM_VEHS: {
        struct V { const char *label, *name, *model; int price; };
        static const V C[] = {{"PIM_MAGM404", "Turreted Limo", "limo2", 20000}, {"PIM_MAGM409", "Baller LE LWB", "baller6", 5000}, {"PIM_EXEC414", "XLS", "xls2", 5000}, {"PIM_MAGM412", "BeeJay XL", "bjxl", 0}, {"PIM_MAGM408", "Buzzard", "buzzard", 25000}, {"PIM_MAGM410", "Cognoscenti", "cognoscenti2", 5000},
            {"PIM_EXEC415", "Brickade", "brickade", 5000}, {"PIM_EXEC416", "Rumpo Custom", "rumpo3", 5000}, {"PIM_EXEC417", "Enduro", "enduro", 0}, {"PIM_EXEC418", "Dune Buggy", "dune", 0}, {"PIM_EXEC419", "Mesa", "mesa3", 5000}, {"PIM_EXEC420", "Volatus", "volatus", 10000}, {"PIM_MAGM417", "SuperVolito", "supervolito", 5000}, {"PIM_MAGM418", "Sanchez", "sanchez", 5000}, {"PIM_MAGM419", "Duneloader", "dloader", 5000}, {"PIM_MAGM420", "Bodhi", "bodhi2", 5000}, {"PIM_MAGM421", "Havok", "havok", 5000}};
        static const V B[] = {{"PI_BIK_4_0_O0", "Slamvan", "slamvan2", 5000}, {"PI_BIK_4_0_O1", "BF Injection", "bfinjection", 0}, {"PI_BIK_4_0_O2", "Moonbeam", "moonbeam", 5000}, {"PI_BIK_4_0_O3", "Dubsta", "dubsta3", 5000}, {"PI_BIK_4_0_O4", "Buzzard", "buzzard", 25000}};
        static const V G[] = {{"PIM_MAGM409", "Baller LE LWB", "baller6", 5000}, {"PIM_MAGM410", "Cognoscenti", "cognoscenti2", 5000}, {"PIM_MAGM411", "Schafter LWB", "schafter6", 5000}, {"PIM_MAGM412", "BeeJay XL", "bjxl", 0}, {"PIM_MAGM413", "Washington", "washington", 0}};
        sub = mc ? "REQUEST VEHICLE" : OrL(ceo ? "PIM_EXEC4TC" : "PIM_EXEC4T", "VEHICLES");
        const V *l = mc ? B : boss ? C : G; int n = mc ? 5 : boss ? 17 : 5;
        for (int i = 0; i < n; ++i) { V v = l[i]; items.push_back({OrL(v.label, v.name), v.price ? Money(v.price) : OrL("PIM_DFREE", "FREE"), "Delivered close to you.", [v] { OrgVehicle(v.model, v.price); }}); }
        break;
    }
    case OM_BIKES:
        sub = "REQUEST MOTORCYCLE";
        for (int i = 0; i < (int)g_garage.size(); ++i) if (N<int>(N_GET_VEHICLE_CLASS_FROM_NAME, ModelHash(g_garage[i].model)) == 8) items.push_back({CarName(g_garage[i].model), "", OrL("PI_BIK_RM_H", "Call in one of your owned Motorcycles."), [i] { CloseMenu(); RequestVehicle(i); }});
        items.push_back({OrL("PI_BIK_1_3_0", "Rat Bike"), OrL("PIM_DFREE", "FREE"), OrL("PI_BIK_RMRB_H", "Call in a basic Motorcycle."), [] { OrgVehicle("ratbike", 0); }});
        break;
    }
    return true;
}

// org ... (tests): registering skips the question
static void OrgTest(const std::vector<std::string> &a) {
    const std::string &c = a[1]; int n = a.size() > 2 ? std::atoi(a[2].c_str()) : 0;
    if (c == "vip" || c == "mc") Log("org: register %s -> %d", c.c_str(), (int)OrgRegister(c == "mc" ? ORG_MC : ORG_VIP));
    else if (c == "leave") OrgLeave();
    else if (c == "solo") g_chSolo = n != 0;
    else if (c == "chal") OrgChallenge(n);
    else if (c == "menu") OpenMenuAt((MenuId)n);
    else if (c == "hire") for (auto &p : PlayersHere()) OrgSend(p.first, "ori", std::to_string(g_org.kind) + "|" + g_org.name + "|" + std::to_string(g_org.colour) + "|0");
    else if (c == "accept") { if (!g_orgInv.empty()) OrgSend(g_orgInv[0].from, "ora"); }
    else if (c == "work") {
        std::string w = a.size() > 2 ? a[2] : ""; int k = a.size() > 3 ? std::atoi(a[3].c_str()) : 0;
        if (w == "head") WorkHeadhunter(); else if (w == "sight") WorkSightseer(); else if (w == "take") WorkTakeover(k); else if (w == "asset") WorkAsset(k); else if (w == "freight") WorkFreight(k != 0);
        else if (w == "special") WorkSpecial(k); else if (w == "piracy") WorkPiracy(); else if (w == "search") WorkSearch(); else if (w == "ground") WorkGround(); else if (w == "joust") WorkJoust(); else if (w == "caged") WorkCaged(); else if (w == "contract") WorkContract(k);
    } else if (c == "state") {
        Log("org: kind %d \"%s\" colour %d boss %u role %d, %d members, %d invites, work \"%s\" on %d", g_org.kind, g_org.name.c_str(), g_org.colour, g_org.boss, g_org.role, (int)g_orgMine.size(), (int)g_orgInv.size(), g_orgObj.text.c_str(), (int)g_orgObj.on);
        for (auto &p : g_orgs) Log("org:   player %u kind %d boss %u \"%s\" colour %d role %d looking %d", p.first, p.second.kind, p.second.boss, p.second.name.c_str(), p.second.colour, p.second.role, (int)p.second.looking);
    }
}
