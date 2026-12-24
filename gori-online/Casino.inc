// ---------------------------------------------------------------- The Diamond Casino (GTA Online's interior, vw_casino_main)
// Chips bought at the cashier, Lucky Wheel (once per in-game day), the podium vehicle (changes every real week),
// roulette (American wheel), blackjack, three card poker, slot machines and Inside Track. Included from GoriOnline.cpp.

static const Vec3 CAS_DOOR = {926.9f, 0, 44.6f, 0, 81.1f, 0};          // walk-in marker next to the main doors
static const Vec3 CAS_CENTER = {1120.f, 0, 240.f, 0, -50.f, 0};
static const Vec3 CAS_CASHIER = {1115.5f, 0, 219.95f, 0, -49.4f, 0};   // in front of the cage
static const Vec3 CAS_WHEEL = {1111.052f, 0, 229.8492f, 0, -49.133f, 0};
static const Vec3 CAS_WHEELSPOT = {1111.05f, 0, 228.75f, 0, -49.6f, 0};
static const Vec3 CAS_PODIUM = {1100.f, 0, 220.f, 0, -49.75f, 0};
static const Vec3 CAS_TRACK = {1094.4f, 0, 262.0f, 0, -51.25f, 0};      // Inside Track seats in front of the big screen
struct CasTable { int game; float x, y, z, h; bool high; };             // game: 0 roulette, 1 blackjack, 2 three card poker
static const CasTable CAS_TABLES[] = {
    {0, 1133.13f, 262.16f, -52.04f, -45.f, false}, {0, 1129.59f, 267.21f, -52.04f, 135.f, false},
    {0, 1144.81f, 252.21f, -52.04f, 135.f, false}, {0, 1148.70f, 248.31f, -52.04f, -45.f, false},
    {0, 1144.43f, 268.33f, -52.84f, -135.f, true}, {0, 1150.36f, 262.72f, -52.84f, 45.f, true},
    {1, 1129.41f, 262.36f, -52.04f, -224.7f, false}, {1, 1144.43f, 247.34f, -52.04f, -224.7f, false},
    {1, 1148.84f, 269.75f, -52.84f, -134.7f, true}, {1, 1151.84f, 266.75f, -52.84f, 45.3f, true},
    {2, 1148.74f, 251.69f, -52.04f, -45.f, false}, {2, 1133.74f, 266.69f, -52.04f, -45.f, false},
    {2, 1146.33f, 261.25f, -52.84f, 45.f, true}, {2, 1143.34f, 264.25f, -52.84f, -135.f, true},
};
static const int NCASTABLES = sizeof(CAS_TABLES) / sizeof(CAS_TABLES[0]);
static int g_casObj[NCASTABLES] = {0}, g_casDealer[NCASTABLES] = {0};
static int g_casWheel = 0, g_casCar = 0, g_casBlip = 0, g_casTable = -1, g_casBet = 100;
static std::vector<int> g_casPeds;
static bool g_casSpawned = false;
static int g_casSlot = 0;            // slot machine object being played
static const char *g_casSlotModel = "";
static void CasinoSitAt(int table);              // CasinoTables.inc: the games themselves
static void CasinoSlotAt(int obj, const char *model);
static bool CasinoTableTick();
static void CasinoTrack();
static int CtTableObj(int i);
static bool g_quiet = false;         // the table says how it went

static std::string CommaNum(long long v) { std::string t = Money(v); t.erase(std::remove(t.begin(), t.end(), '$'), t.end()); return t; }
static int Chips() { return g_chips; }
static bool PayChips(int n) {
    if (g_chips < n) { Notify("~r~Not enough chips.~s~ Buy more at the cashier."); Sound("ERROR", "HUD_FRONTEND_DEFAULT_SOUNDSET"); return false; }
    g_chips -= n; return true;
}
static void WinChips(int n) { g_chips += n; if (g_chips > 2000000000) g_chips = 2000000000; }
static long long EpochNow() { return (long long)std::time(nullptr); }

// the podium vehicle changes every real week (a super or sports car from the catalogue)
static std::string PodiumModel() {
    std::vector<const VehRow *> pool;
    for (const VehRow &r : VEH_ROWS) if ((r.cls == 6 || r.cls == 7) && !r.weapon && r.price >= 400000) pool.push_back(&r);
    if (pool.empty()) return "zentorno";
    unsigned week = (unsigned)(EpochNow() / 604800);
    return pool[(week * 2654435761u >> 7) % pool.size()]->model;
}
static void GiveVehicle(const std::string &model, const char *why) {
    std::string where = FreeGarage();
    if (where == "!") { Notify(std::string("~r~Your garages are full~s~, so the ") + why + " went to waste. Sell a vehicle first."); return; }
    GVeh g; g.prop = where; g.model = model; g.plate = "DIAMOND";
    g_garage.push_back(g);
    Save();
    Notify("~g~" + CarName(model) + "~s~ delivered to: ~b~" + GarageLabel(where) + "~s~.");
}

static int SpawnStaff(uint32_t m, float x, float y, float z, float h, const char *scenario) {
    if (!LoadModel(m)) return 0;
    int p = N<int>(N_CREATE_PED, 4, m, x, y, z, h, 0, 0);
    N(N_SET_PED_DEFAULT_COMPONENT_VARIATION, p);
    N(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, p, 1);
    N(N_SET_ENTITY_INVINCIBLE, p, 1);
    N(N_SET_PED_CAN_RAGDOLL, p, 0);
    if (scenario) N(N_TASK_START_SCENARIO_IN_PLACE, p, scenario, 0, 1);
    return p;
}
static Vec3 TableOffset(const CasTable &t, float lx, float ly) {
    float r = t.h * 3.14159265f / 180.f, c = std::cos(r), s = std::sin(r);
    return V3(t.x + lx * c - ly * s, t.y + lx * s + ly * c, t.z);
}
// the dealers and a few guests (bar, slots, Inside Track): called again every 2 s, for whoever was made before the floor was
// there and fell through it (2026-12-22: tables without a dealer), or was taken away by the game
static void CasinoStaff() {
    auto gone = [](int p, float z) { return !Exists(p) || Dead(p) || Pos(p).z < z - 2.f; };
    static const uint32_t dealers[2] = {Joaat("s_f_y_casino_01"), Joaat("s_m_y_casino_01")};
    for (int i = 0; i < NCASTABLES; ++i) {
        const CasTable &t = CAS_TABLES[i];
        if (!gone(g_casDealer[i], t.z)) continue;
        if (Exists(g_casDealer[i])) DeleteEntity(g_casDealer[i]);
        Vec3 d = TableOffset(t, 0.f, 0.95f);
        g_casDealer[i] = SpawnStaff(dealers[i % 2], d.x, d.y, d.z, t.h + 180.f, "WORLD_HUMAN_STAND_IMPATIENT_UPRIGHT");
    }
    static const float guests[][4] = {{1116.0f, 236.0f, -49.8f, 120.f}, {1123.0f, 232.0f, -49.8f, 300.f}, {1105.0f, 232.5f, -49.8f, 90.f},
                                      {1131.0f, 250.0f, -51.0f, 200.f}, {1138.0f, 241.0f, -51.0f, 30.f}, {1092.0f, 258.0f, -51.2f, 45.f}};
    static const char *gm[] = {"a_f_y_bevhills_01", "a_m_y_bevhills_01", "a_f_m_bevhills_02", "a_m_m_bevhills_02", "a_f_y_vinewood_02", "a_m_y_vinewood_03"};
    static const char *gs[] = {"WORLD_HUMAN_STAND_MOBILE", "WORLD_HUMAN_DRINKING", "WORLD_HUMAN_HANG_OUT_STREET", "WORLD_HUMAN_STAND_IMPATIENT", "WORLD_HUMAN_DRINKING", "WORLD_HUMAN_SMOKING"};
    g_casPeds.resize(7, 0);
    if (gone(g_casPeds[6], -50.f)) {   // the cashier in her cage
        if (Exists(g_casPeds[6])) DeleteEntity(g_casPeds[6]);
        g_casPeds[6] = SpawnStaff(Joaat("u_f_m_casinocash_01"), 1117.6f, 219.95f, -49.4f, 90.f, "WORLD_HUMAN_STAND_IMPATIENT_UPRIGHT");
    }
    for (int i = 0; i < 6; ++i) {
        if (!gone(g_casPeds[i], guests[i][2])) continue;
        if (Exists(g_casPeds[i])) DeleteEntity(g_casPeds[i]);
        g_casPeds[i] = SpawnStaff(Joaat(gm[i]), guests[i][0], guests[i][1], guests[i][2], guests[i][3], gs[i]);
    }
}
static void CasinoSpawn() {
    g_casSpawned = true;
    uint32_t wheel = Joaat("vw_prop_vw_luckywheel_02a");
    if (LoadModel(wheel)) {
        g_casWheel = N<int>(N_CREATE_OBJECT_NO_OFFSET, wheel, CAS_WHEEL.x, CAS_WHEEL.y, CAS_WHEEL.z, 0, 0, 0);
        N(N_SET_ENTITY_HEADING, g_casWheel, 0.f);
        N(N_FREEZE_ENTITY_POSITION, g_casWheel, 1);
    }
    uint32_t car = Joaat(PodiumModel().c_str());
    if (LoadModel(car)) {
        g_casCar = N<int>(N_CREATE_VEHICLE, car, CAS_PODIUM.x, CAS_PODIUM.y, CAS_PODIUM.z + 0.4f, 0.f, 0, 0, 0);
        N<int>(N_SET_VEHICLE_ON_GROUND_PROPERLY, g_casCar, 5.0f);
        N(N_FREEZE_ENTITY_POSITION, g_casCar, 1);
        N(N_SET_ENTITY_INVINCIBLE, g_casCar, 1);
        N(N_SET_VEHICLE_DOORS_LOCKED, g_casCar, 2);
        N(N_SET_VEHICLE_DIRT_LEVEL, g_casCar, 0.f);
    }
    uint32_t rou = Joaat("vw_prop_casino_roulette_01"), rouHi = Joaat("vw_prop_casino_roulette_01b");
    for (int i = 0; i < NCASTABLES; ++i) {
        const CasTable &t = CAS_TABLES[i];
        if (t.game == 0) {
            uint32_t m = t.high ? rouHi : rou;
            if (LoadModel(m)) {
                g_casObj[i] = N<int>(N_CREATE_OBJECT_NO_OFFSET, m, t.x, t.y, t.z, 0, 0, 0);
                N(N_SET_ENTITY_HEADING, g_casObj[i], t.h);
                N(N_FREEZE_ENTITY_POSITION, g_casObj[i], 1);
            }
        }
        else CtTableObj(i);
    }
    CasinoStaff();
    Log("casino: spawned wheel %d, podium %s %d, %d tables", g_casWheel, PodiumModel().c_str(), g_casCar, NCASTABLES);
}
static void CasinoDespawn() {
    g_casSpawned = false;
    DeleteEntity(g_casWheel);
    if (g_casCar) { N(N_SET_ENTITY_AS_MISSION_ENTITY, g_casCar, 1, 1); N(N_DELETE_VEHICLE, &g_casCar); g_casCar = 0; }
    for (int i = 0; i < NCASTABLES; ++i) { DeleteEntity(g_casObj[i]); DeleteEntity(g_casDealer[i]); }
    for (int &p : g_casPeds) DeleteEntity(p);
    g_casPeds.clear();
}

// ---- Lucky Wheel: 20 segments of 18 degrees, prizes in the order of the wheel's artwork
struct WheelPrize { int kind; int amount; const char *text; };          // kind: 0 cash, 1 chips, 2 RP, 3 vehicle, 4 mystery
static const WheelPrize WHEEL[20] = {
    {0, 15000, "$15,000"}, {2, 2500, "2,500 RP"}, {0, 20000, "$20,000"}, {1, 10000, "10,000 chips"}, {0, 25000, "$25,000"},
    {2, 5000, "5,000 RP"}, {0, 30000, "$30,000"}, {1, 15000, "15,000 chips"}, {0, 15000, "$15,000"}, {2, 7500, "7,500 RP"},
    {1, 20000, "20,000 chips"}, {4, 0, "Mystery prize"}, {0, 15000, "$15,000"}, {2, 10000, "10,000 RP"}, {0, 40000, "$40,000"},
    {1, 25000, "25,000 chips"}, {0, 15000, "$15,000"}, {2, 15000, "15,000 RP"}, {3, 0, "the Podium Vehicle"}, {0, 50000, "$50,000"},
};
static bool LoadAnimDict(const char *d);
static void ActCam(Vec3 c, Vec3 t, float fov);
static void ActCamEnd();
static bool IsFemale();
static void WheelPose(const char *clip, bool loop, bool wait) {   // the player's own animations at the wheel
    const char *d = IsFemale() ? "anim_casino_a@amb@casino@games@lucky7wheel@female" : "anim_casino_a@amb@casino@games@lucky7wheel@male";
    if (!LoadAnimDict(d)) return;
    N(N_TASK_PLAY_ANIM, Me(), d, clip, 8.f, -8.f, -1, loop ? 1 : 2, 0.f, 0, 0, 0);
    if (!wait) return;
    int ms = (int)(N<float>(N_GET_ANIM_DURATION, d, clip) * 1000.f), t0 = Now();
    while (Now() - t0 < std::max(300, std::min(6000, ms - 120))) { N(N_DISABLE_ALL_CONTROL_ACTIONS, 0); Wait(0); }
}
static void SpinWheel() {
    long long now = EpochNow();
    if (now < g_wheelNext) {
        int mins = (int)((g_wheelNext - now + 59) / 60);
        Notify("The Lucky Wheel is ready again in ~b~" + std::to_string(mins) + " min~s~.");
        return;
    }
    int seg = Rand(20);
    if (WHEEL[seg].kind == 3 && Rand(3) != 0) seg = (seg + 1) % 20;     // the car is a bit rarer, like in Online
    g_wheelNext = now + 48 * 60;                                           // one in-game day
    Save();
    N(N_SET_CURRENT_PED_WEAPON, Me(), Joaat("WEAPON_UNARMED"), 1);
    N(N_TASK_GO_STRAIGHT_TO_COORD, Me(), CAS_WHEEL.x - 1.5f, CAS_WHEEL.y - 0.97f, CAS_WHEEL.z - 0.5f, 1.f, 3000, 312.2f, 0.f);
    for (int t0 = Now(); Now() - t0 < 3000 && N<int>(N_GET_SCRIPT_TASK_STATUS, Me(), Joaat("SCRIPT_TASK_GO_STRAIGHT_TO_COORD")) != 7;) { N(N_DISABLE_ALL_CONTROL_ACTIONS, 0); Wait(0); }
    ActCam(V3(CAS_WHEEL.x + 0.7f, CAS_WHEEL.y - 3.6f, CAS_WHEEL.z + 1.2f), V3(CAS_WHEEL.x, CAS_WHEEL.y, CAS_WHEEL.z + 0.6f), 50.f);
    WheelPose("enter_right_to_baseidle", false, true);
    WheelPose("enter_to_armraisedidle", false, true);
    WheelPose("armraisedidle_to_spinningidle_high", false, false);
    int pull = Now(); while (Now() - pull < 650) Wait(0);
    Sound("Spin_Start", "dlc_vw_casino_lucky_wheel_sounds");
    float target = 360.f * 5 + seg * 18.f, start = 0.f;
    int t0 = Now(), dur = 8000;
    for (;;) {
        float k = (Now() - t0) / (float)dur;
        if (k >= 1.f) break;
        float e = 1.f - (1.f - k) * (1.f - k) * (1.f - k);                // ease out
        if (Exists(g_casWheel)) N(N_SET_ENTITY_ROTATION, g_casWheel, 0.f, -(start + (target - start) * e), 0.f, 2, 1);
        if (Now() - pull > 2300 && pull) { WheelPose("spinningidle_high", true, false); pull = 0; }
        N(N_DISABLE_ALL_CONTROL_ACTIONS, 0); N(N_HIDE_HUD_AND_RADAR_THIS_FRAME);
        DrawShard();
        Wait(0);
    }
    if (Exists(g_casWheel)) N(N_SET_ENTITY_ROTATION, g_casWheel, 0.f, -target, 0.f, 2, 1);
    WheelPose(WHEEL[seg].kind == 3 ? "win_huge" : WHEEL[seg].kind == 4 ? "win_big" : "win", false, false);
    WheelPrize p = WHEEL[seg];
    if (p.kind == 4) { static const WheelPrize myst[] = {{0, 100000, "$100,000"}, {1, 50000, "50,000 chips"}, {2, 25000, "25,000 RP"}}; p = myst[Rand(3)]; }
    Sound("Win", "dlc_vw_casino_lucky_wheel_sounds");
    Shard("~y~LUCKY WHEEL", std::string("You won ") + p.text + "!");
    if (p.kind == 0) AddCash(p.amount);
    else if (p.kind == 1) WinChips(p.amount);
    else if (p.kind == 2) GiveRP(p.amount, "Lucky Wheel");
    else if (p.kind == 3) GiveVehicle(PodiumModel(), "podium vehicle");
    for (int t0 = Now(); Now() - t0 < 4500;) { N(N_DISABLE_ALL_CONTROL_ACTIONS, 0); DrawShard(); Wait(0); }
    ActCamEnd();
    N(N_CLEAR_PED_TASKS, Me());
    Save();
}

// ---- cards
static int g_deck[52], g_deckPos = 52;
static void Shuffle() { for (int i = 0; i < 52; ++i) g_deck[i] = i; for (int i = 51; i > 0; --i) { int j = Rand(i + 1); std::swap(g_deck[i], g_deck[j]); } g_deckPos = 0; }
static int Draw() { if (g_deckPos >= 52) Shuffle(); return g_deck[g_deckPos++]; }
static int Rank(int c) { return c % 13 + 1; }       // 1 = ace ... 13 = king
static std::string CardName(int c) {
    static const char *r[] = {"", "A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K"};
    static const char *s[] = {"~r~H~s~", "~r~D~s~", "C", "S"};
    return std::string(r[Rank(c)]) + s[c / 13];
}
static std::string HandName(const std::vector<int> &h, bool hideSecond = false) {
    std::string t;
    for (size_t i = 0; i < h.size(); ++i) t += (i ? " " : "") + (hideSecond && i == 1 ? std::string("??") : CardName(h[i]));
    return t;
}

// ---- blackjack (dealer stands on 17, blackjack pays 3:2, double on the first two cards)
struct BJ { bool active = false; int bet = 0; std::vector<int> me, dealer; std::string last; } g_bj;
static int BJValue(const std::vector<int> &h) {
    int v = 0, aces = 0;
    for (int c : h) { int r = Rank(c); if (r == 1) { aces++; v += 11; } else v += r > 10 ? 10 : r; }
    while (v > 21 && aces) { v -= 10; aces--; }
    return v;
}
static void BJFinish() {
    while (BJValue(g_bj.dealer) < 17) g_bj.dealer.push_back(Draw());
    int p = BJValue(g_bj.me), d = BJValue(g_bj.dealer);
    bool natural = g_bj.me.size() == 2 && p == 21, dnat = g_bj.dealer.size() == 2 && d == 21;
    int win = 0; std::string res;
    if (p > 21) res = "Bust";
    else if (natural && !dnat) { win = g_bj.bet + g_bj.bet * 3 / 2; res = "Blackjack!"; }
    else if (d > 21 || p > d) { win = g_bj.bet * 2; res = "You win"; }
    else if (p == d) { win = g_bj.bet; res = "Push"; }
    else res = "Dealer wins";
    WinChips(win);
    g_bj.last = res + " | You " + HandName(g_bj.me) + " (" + std::to_string(p) + ")  Dealer " + HandName(g_bj.dealer) + " (" + std::to_string(d) + ")";
    if (!g_quiet) Notify("~b~Blackjack~s~: " + res + (win > g_bj.bet ? " ~g~+" + std::to_string(win - g_bj.bet) + " chips" : ""));
    if (!g_quiet) Sound(win > g_bj.bet ? "WIN" : "LOSER", "HUD_AWARDS");
    g_bj.active = false;
    Save();
}
static void BJDeal(int bet) {
    if (!PayChips(bet)) return;
    if (g_deckPos > 40) Shuffle();
    g_bj = BJ(); g_bj.active = true; g_bj.bet = bet;
    g_bj.me = {Draw(), Draw()}; g_bj.dealer = {Draw(), Draw()};
    if (BJValue(g_bj.me) == 21 || BJValue(g_bj.dealer) == 21) BJFinish();
}

// ---- three card poker (ante + play, dealer qualifies with queen high, ante bonus for straights and better)
static int PokerScore(std::vector<int> h) {           // category * 10^6 + high cards
    std::vector<int> r; for (int c : h) { int k = Rank(c); r.push_back(k == 1 ? 14 : k); }
    std::sort(r.begin(), r.end(), std::greater<int>());
    bool flush = h[0] / 13 == h[1] / 13 && h[1] / 13 == h[2] / 13;
    bool straight = (r[0] - r[1] == 1 && r[1] - r[2] == 1) || (r[0] == 14 && r[1] == 3 && r[2] == 2);
    if (r[0] == 14 && r[1] == 3 && r[2] == 2) r = {3, 2, 1};
    int high = r[0] * 225 + r[1] * 15 + r[2];
    if (straight && flush) return 5000000 + high;
    if (r[0] == r[1] && r[1] == r[2]) return 4000000 + high;
    if (straight) return 3000000 + high;
    if (flush) return 2000000 + high;
    if (r[0] == r[1] || r[1] == r[2]) { int pr = r[1], k = r[0] == r[1] ? r[2] : r[0]; return 1000000 + pr * 15 + k; }
    return high;
}
static const char *PokerName(int s) { static const char *n[] = {"High card", "Pair", "Flush", "Straight", "Three of a kind", "Straight flush"}; return n[s / 1000000]; }
struct TCP { bool active = false; int ante = 0; std::vector<int> me, dealer; std::string last; } g_tcp;
static void TCPDeal(int ante) {
    if (!PayChips(ante)) return;
    Shuffle();
    g_tcp = TCP(); g_tcp.active = true; g_tcp.ante = ante;
    g_tcp.me = {Draw(), Draw(), Draw()}; g_tcp.dealer = {Draw(), Draw(), Draw()};
}
static void TCPResolve(bool play) {
    int ps = PokerScore(g_tcp.me), ds = PokerScore(g_tcp.dealer), win = 0;
    std::string res;
    if (!play) res = "Folded";
    else if (!PayChips(g_tcp.ante)) return;
    else {
        bool qualifies = ds >= 1000000 || ds >= 12 * 225;
        if (!qualifies) { win = g_tcp.ante * 2 + g_tcp.ante; res = "Dealer doesn't qualify"; }
        else if (ps > ds) { win = g_tcp.ante * 4; res = "You win"; }
        else if (ps == ds) { win = g_tcp.ante * 2; res = "Push"; }
        else res = "Dealer wins";
        int cat = ps / 1000000;
        int bonus = cat == 5 ? 5 : cat == 4 ? 4 : cat == 3 ? 1 : 0;
        if (bonus) { win += g_tcp.ante * bonus; res += " + ante bonus"; }
    }
    WinChips(win);
    g_tcp.last = res + " | You " + HandName(g_tcp.me) + " (" + PokerName(ps) + ")  Dealer " + HandName(g_tcp.dealer) + " (" + PokerName(ds) + ")";
    if (!g_quiet) Notify("~b~Three Card Poker~s~: " + g_tcp.last);
    g_tcp.active = false;
    Save();
}

// ---- roulette (American: 0, 00 and 1-36)
static const int RED[] = {1, 3, 5, 7, 9, 12, 14, 16, 18, 19, 21, 23, 25, 27, 30, 32, 34, 36};
static bool IsRed(int n) { for (int r : RED) if (r == n) return true; return false; }

// ---- Inside Track
static const char *HORSES[6] = {"Dancin' Poppy", "Black Rock Rooster", "Tax The Poor", "Sir Scrambled", "Wee Scotch", "Downtown Renown"};

// ---- menus (opened with E at each spot)
enum { CM_CASHIER = 100 };   // the games: CasinoTables.inc
static bool CasinoMenu(int id, std::string &title, std::string &sub, std::vector<Item> &items) {
    switch (id) {
    case CM_CASHIER: {
        title = "Cashier"; sub = "CASHIER SERVICES";
        bool bonus = EpochNow() >= g_bonusNext;
        items.push_back({"Visitor Bonus", bonus ? "1,000" : "", bonus ? "Collect your free chips. You can come back for more tomorrow." : "You have already collected today's free chips.", [bonus] {
            if (!bonus) return;
            g_bonusNext = EpochNow() + 24 * 3600; WinChips(1000); Save(); Sound("PURCHASE", "HUD_LIQUOR_STORE_SOUNDSET");
        }});
        for (int n : {1000, 5000, 10000, 50000, 250000})
            items.push_back({"Acquire " + CommaNum(n) + " Chips", Money(n), "You have " + CommaNum(g_chips) + " chips. One chip costs $1.", [n] { PayWhat what("casino chips"); if (Pay(n)) { WinChips(n); Save(); } }});
        items.push_back({"Trade In Chips", Money(g_chips), "Turn all your chips back into cash.", [] { if (g_chips > 0) { AddCash(g_chips); g_chips = 0; Save(); Sound("PURCHASE", "HUD_LIQUOR_STORE_SOUNDSET"); } }});
        return true;
    }
    }
    return false;
}
static void OpenCasinoMenu(int id) { g_menuOpen = true; g_stack.clear(); Open((MenuId)id); }

// ---- per-frame logic
static void CasinoTick() {
    int me = Me(); Vec3 mp = Pos(me);
    if (!g_casBlip) g_casBlip = CoordBlip(CAS_DOOR, 679, 0, "Diamond Casino", true);
    bool onFoot = !InAnyVehicle();
    // front door: walk in
    float dd = Dist(mp, CAS_DOOR);
    if (dd < 40.f) Marker(CAS_DOOR, 240, 200, 80);
    if (dd < 1.5f && onFoot && !g_menuOpen) {
        Help("Press ~INPUT_CONTEXT~ to enter the ~y~Diamond Casino~s~.");
        if (JustPressed(51)) { const InteriorDef *d = FindInterior("casino"); if (d) TeleportInside(*d); return; }
    }
    bool inside = Dist(mp, CAS_CENTER) < 80.f && mp.z < -40.f;
    if (CasinoTableTick()) return;
    if (!inside) { if (g_casSpawned) CasinoDespawn(); return; }
    static int since = 0, staffAt = 0;
    if (!g_casSpawned) {   // once the room is there (10 s at most)
        if (!since) since = Now();
        int room = N<int>(N_GET_INTERIOR_FROM_ENTITY, me);
        if (Now() - since < 10000 && (!room || !NB(N<int>(N_IS_INTERIOR_READY, room)) || !NB(N<int>(N_HAS_COLLISION_LOADED_AROUND_ENTITY, me)))) return;
        since = 0;
        CasinoSpawn(); staffAt = Now() + 2000;
    }
    if (Now() > staffAt) { staffAt = Now() + 2000; CasinoStaff(); }
    // the podium car turns slowly
    if (Exists(g_casCar)) N(N_SET_ENTITY_HEADING, g_casCar, std::fmod(Now() / 60.f, 360.f));
    if (g_menuOpen) return;
    const InteriorDef *lobby = FindInterior("casino");
    Vec3 exitPos = V3(lobby->x, lobby->y, lobby->z);
    struct Spot { Vec3 p; const char *help; int menu; };
    if (Dist(mp, exitPos) < 25.f) Marker(exitPos, 93, 182, 229);
    if (Dist(mp, exitPos) < 1.5f) { Help("Press ~INPUT_CONTEXT~ to leave the casino."); if (JustPressed(51)) { Teleport(CAS_DOOR.x, CAS_DOOR.y - 1.5f, CAS_DOOR.z, 180.f); return; } }
    if (Dist(mp, CAS_CASHIER) < 20.f) Marker(CAS_CASHIER, 120, 220, 120);
    if (Dist(mp, CAS_CASHIER) < 1.5f) { Help("Press ~INPUT_CONTEXT~ to use the cashier services."); if (JustPressed(51)) OpenCasinoMenu(CM_CASHIER); return; }
    if (Dist(mp, CAS_WHEELSPOT) < 12.f) Marker(CAS_WHEELSPOT, 240, 200, 80);
    if (Dist(mp, CAS_WHEELSPOT) < 1.2f) { Help("Press ~INPUT_CONTEXT~ to spin the ~y~Lucky Wheel~s~."); if (JustPressed(51)) SpinWheel(); return; }
    if (Dist(mp, CAS_TRACK) < 3.0f) { Help("Press ~INPUT_CONTEXT~ to bet on ~b~Inside Track~s~."); if (JustPressed(51)) CasinoTrack(); return; }
    for (int i = 0; i < NCASTABLES; ++i) {
        const CasTable &t = CAS_TABLES[i];
        if (Dist2(mp, V3(t.x, t.y, 0)) < 2.4f && std::fabs(mp.z - t.z) < 2.5f) {
            static const char *g[] = {"roulette", "blackjack", "three card poker"};
            Help(std::string("Press ~INPUT_CONTEXT~ to play ~b~") + g[t.game] + "~s~" + (t.high ? " (high limit)." : "."));
            if (JustPressed(51)) { g_casTable = i; CasinoSitAt(i); }
            return;
        }
    }
    static const char *slots[] = {"vw_prop_casino_slot_01a", "vw_prop_casino_slot_02a", "vw_prop_casino_slot_03a", "vw_prop_casino_slot_04a",
                                  "vw_prop_casino_slot_05a", "vw_prop_casino_slot_06a", "vw_prop_casino_slot_07a", "vw_prop_casino_slot_08a"};
    static int nextSlotScan = 0;
    if (Now() > nextSlotScan) {
        nextSlotScan = Now() + 250; g_casSlot = 0;
        for (const char *s : slots) { int o = N<int>(N_GET_CLOSEST_OBJECT_OF_TYPE, mp.x, mp.y, mp.z, 1.3f, Joaat(s), 0, 0, 0); if (o) { g_casSlot = o; g_casSlotModel = s; break; } }
    }
    if (g_casSlot) { Help("Press ~INPUT_CONTEXT~ to play the ~b~slot machine~s~."); if (JustPressed(51)) CasinoSlotAt(g_casSlot, g_casSlotModel); }
}

// ---------------------------------------------------------------- Garage elevator menu (garages live in GoriOnline.cpp)
enum { GM_GARAGE = 140 };
static bool GarageMenu(int id, std::string &title, std::string &sub, std::vector<Item> &items) {
    if (id != GM_GARAGE || g_garProp < 0) return false;
    int pi = g_garProp;
    const GLayout *L; GInst I; int per, pages; std::string key;
    GarageOf(pi, g_garPage, L, I, per, pages, key);
    title = PROPS[pi].type == T_HANGAR ? "Hangar" : "Garage"; sub = PROPS[pi].name;
    items.push_back({"Leave to the street", "", "Walk out of the building.", [] { CloseMenu(); LeaveGarageOnFoot(false); }});
    if (PropInterior(pi) && PROPS[pi].type != T_KOSATKA && PROPS[pi].type != T_HANGAR)
        items.push_back({"Elevator to the property", "", "Go up to the property itself.", [] { CloseMenu(); LeaveGarageOnFoot(true); }});
    for (int f = 0; f < pages; ++f)
        if (f != g_garPage) items.push_back({"Floor " + std::to_string(f + 1), ">", "Vehicles " + std::to_string(f * per + 1) + "-" + std::to_string((f + 1) * per) + ".",
                                             [pi, f] { CloseMenu(); N(N_DO_SCREEN_FADE_OUT, 300); Wait(350); SpawnGarage(pi, f, true); N(N_DO_SCREEN_FADE_IN, 400); }});
    return true;
}
static void OpenGarageMenu() { g_menuOpen = true; g_stack.clear(); Open((MenuId)GM_GARAGE); }
