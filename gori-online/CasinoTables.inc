// ---------------------------------------------------------------- the casino's games played at the table, as in GTA Online
// Blackjack and three card poker: you sit down, the dealer's cards are the game's own card models on the cloth, the hands'
// values are in timer bars and the choices in the instructional buttons. Roulette: a cursor over the cloth (the numbers a
// bet covers light up), as many bets as you like, the wheel and the ball with the game's own animations. Slot machines: the
// machine's own reels. The rules and the payouts are Casino.inc's.
// Everything is laid out in the table's own space: x right, y away from the players (the dealer is at +y), z up.

static bool g_ctRolled = false;   // roulette: a number has come up since you sat down
enum { CT_OFF, CT_BET, CT_DEAL, CT_TURN, CT_DEALER, CT_RESULT, CT_SPIN, CT_BALL };
struct CtCard { int card = 0, obj = 0; Vec3 a{}, b{}; float h = 0.f; int at = 0; bool down = false, mine = false; };
struct CtBet { int kind = 0, number = 0, amount = 0; std::vector<int> chips; };
static struct {
    int phase = CT_OFF, table = -1, game = 0, obj = 0, at = 0, step = 0, win = 0, scene = -1, from = 0;
    float heading = 0.f;
    Vec3 stood{};
    std::vector<CtCard> cards;
    std::vector<int> chips;
    std::string msg;
    int cell = 0, ball = 0, number = 0, lastBet = 0;   // roulette
    std::vector<CtBet> bets;
    int reels[3] = {0, 0, 0}, blur[3] = {0, 0, 0}, stop[3] = {0, 0, 0};   // slots
} g_ct;

static Vec3 CtAt(float x, float y, float z) { return N<Vec3>(N_GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS, g_ct.obj, x, y, z); }
static void CtPhase(int p) { g_ct.phase = p; g_ct.at = Now(); g_ct.step = 0; }
static std::string CtCardModel(int c) {
    static const char *r[] = {"", "ace", "02", "03", "04", "05", "06", "07", "08", "09", "10", "jack", "queen", "king"};
    static const char *s[] = {"hrt", "dia", "club", "spd"};   // the order of CardName()
    return std::string("vw_prop_cas_card_") + s[c / 13] + "_" + r[Rank(c)];
}
static int CtProp(const char *model, const Vec3 &p, float rx, float rz) {
    uint32_t m = Joaat(model);
    if (!LoadModel(m)) return 0;
    int o = N<int>(N_CREATE_OBJECT_NO_OFFSET, m, p.x, p.y, p.z, 0, 0, 0);
    N(N_SET_ENTITY_ROTATION, o, rx, 0.f, rz, 2, 1);
    N(N_SET_ENTITY_COLLISION, o, 0, 0);
    N(N_FREEZE_ENTITY_POSITION, o, 1);
    N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m);
    return o;
}
static void CtClear() {
    for (CtCard &c : g_ct.cards) DeleteEntity(c.obj);
    for (int &o : g_ct.chips) DeleteEntity(o);
    g_ct.cards.clear(); g_ct.chips.clear();
}
// a stack of chips worth n at a spot of the table: the biggest chips first, at most 8
static void CtStack(std::vector<int> &out, int n, float x, float y, float z = 0.9455f) {
    static const struct { int v; const char *m; } CHIP[] = {{10000, "vw_prop_chip_10kdollar_x1"}, {5000, "vw_prop_chip_5kdollar_x1"}, {1000, "vw_prop_chip_1kdollar_x1"},
        {500, "vw_prop_chip_500dollar_x1"}, {100, "vw_prop_chip_100dollar_x1"}, {50, "vw_prop_chip_50dollar_x1"}, {10, "vw_prop_chip_10dollar_x1"}};
    int k = 0;
    for (auto &c : CHIP) while (n >= c.v && k < 8) { n -= c.v; if (int o = CtProp(c.m, CtAt(x, y, z + 0.0053f * k), 0.f, g_ct.heading + 37.f * k)) out.push_back(o); ++k; }
}

// ---- the table's own model where the interior has none
static int CtTableObj(int i) {
    const CasTable &t = CAS_TABLES[i];
    static const char *M[3][3] = {{"vw_prop_casino_roulette_01", "vw_prop_casino_roulette_01b", nullptr}, {"vw_prop_casino_blckjack_01", "vw_prop_casino_blckjack_01b", nullptr},
                                  {"vw_prop_casino_3cardpoker_01", "vw_prop_casino_3cardpoker_01b", nullptr}};
    for (int k = 0; M[t.game][k]; ++k)
        if (int o = N<int>(N_GET_CLOSEST_OBJECT_OF_TYPE, t.x, t.y, t.z, 1.2f, Joaat(M[t.game][k]), 0, 0, 0)) return o;
    uint32_t m = Joaat(M[t.game][t.high ? 1 : 0]);
    if (!LoadModel(m)) return 0;
    int o = g_casObj[i] = N<int>(N_CREATE_OBJECT_NO_OFFSET, m, t.x, t.y, t.z, 0, 0, 0);
    N(N_SET_ENTITY_HEADING, o, t.h); N(N_FREEZE_ENTITY_POSITION, o, 1);
    Log("casino: table %d made", i);
    return o;
}
static void CtDealer(const char *anim, const char *dict = nullptr) {
    if (g_ct.table < 0 || !Exists(g_casDealer[g_ct.table])) return;
    const char *d = dict ? dict : g_ct.game == 0 ? "anim_casino_b@amb@casino@games@roulette@dealer" : g_ct.game == 1 ? "anim_casino_b@amb@casino@games@blackjack@dealer"
                                                                                           : "anim_casino_b@amb@casino@games@threecardpoker@dealer";
    if (LoadAnimDict(d)) N(N_TASK_PLAY_ANIM, g_casDealer[g_ct.table], d, anim, 3.f, -3.f, -1, 0, 0.f, 0, 0, 0);
}
static void CtCam(const Vec3 &c, const Vec3 &t, float fov) { ActCam(c, t, fov); }
static void CtSit() {   // onto the chair at the cards' side of the table, with the players' own sitting animation
    int best = -1; float bd = 1e9f;
    Vec3 want = CtAt(0.35f, -0.85f, 0.5f);
    for (int k = 1; k <= 4; ++k) {
        std::string n = "Chair_Base_0" + std::to_string(k);
        int b = N<int>(N_GET_ENTITY_BONE_INDEX_BY_NAME, g_ct.obj, n.c_str());
        if (b < 0) continue;
        Vec3 w = N<Vec3>(N_GET_WORLD_POSITION_OF_ENTITY_BONE, g_ct.obj, b);
        float d = Dist(w, want);
        if (d < bd) { bd = d; best = b; }
    }
    if (best < 0) return;
    Vec3 p = N<Vec3>(N_GET_WORLD_POSITION_OF_ENTITY_BONE, g_ct.obj, best), r = N<Vec3>(N_GET_ENTITY_BONE_ROTATION, g_ct.obj, best);
    const char *d = "anim_casino_b@amb@casino@games@shared@player@";
    if (!LoadAnimDict(d)) return;
    g_ct.scene = N<int>(N_CREATE_SYNCHRONIZED_SCENE, p.x, p.y, p.z, r.x, r.y, r.z, 2);
    N(N_SET_SYNCHRONIZED_SCENE_LOOPED, g_ct.scene, 1);
    N(N_TASK_SYNCHRONIZED_SCENE, Me(), g_ct.scene, d, "idle_cardgames", 8.f, -8.f, 0, 0, 1000.f, 0);
}
static void CtLeave() {
    if (g_ct.phase == CT_OFF) return;
    CtClear();
    for (CtBet &b : g_ct.bets) for (int &o : b.chips) DeleteEntity(o);
    g_ct.bets.clear();
    DeleteEntity(g_ct.ball);
    for (int k = 0; k < 3; ++k) { DeleteEntity(g_ct.reels[k]); DeleteEntity(g_ct.blur[k]); }
    ActCamEnd();
    if (g_ct.scene >= 0) { N(N_CLEAR_PED_TASKS_IMMEDIATELY, Me()); g_ct.scene = -1; }
    N(N_FREEZE_ENTITY_POSITION, Me(), 0);
    if (Dist(Pos(Me()), g_ct.stood) > 0.3f) N(N_SET_ENTITY_COORDS_NO_OFFSET, Me(), g_ct.stood.x, g_ct.stood.y, g_ct.stood.z, 0, 0, 0);
    N(N_SET_ENTITY_VISIBLE, Me(), 1, 0);
    g_ct.phase = CT_OFF; g_ct.table = -1; g_ct.game = 0;
    g_noPauseUntil = Now() + 600;
    Save();
}
static bool CtHigh() { return g_ct.table >= 0 && CAS_TABLES[g_ct.table].high; }
static void CtLimits(int &lo, int &hi) {
    if (g_ct.game == 0) { lo = CtHigh() ? 100 : 10; hi = CtHigh() ? 5000 : 500; }
    else { lo = CtHigh() ? 500 : 50; hi = CtHigh() ? 10000 : 1000; }
}
static void CtStep(int d) {   // the bet, one chip value up or down
    static const int V[] = {10, 50, 100, 200, 500, 1000, 2000, 5000, 10000};
    int lo, hi; CtLimits(lo, hi);
    int k = 0; while (k < 8 && V[k] < g_casBet) ++k;
    k = std::max(0, std::min(8, k + d));
    g_casBet = std::max(lo, std::min(hi, V[k]));
    Sound("DLC_VW_BET_UP", "dlc_vw_table_games_frontend_sounds");
}
static void CasinoSitAt(int table) {
    g_ctRolled = false;
    const CasTable &t = CAS_TABLES[table];
    g_ct = {};
    g_ct.table = table; g_ct.game = t.game; g_ct.stood = Pos(Me());
    g_ct.obj = CtTableObj(table);
    if (!g_ct.obj) return;
    g_ct.heading = N<float>(N_GET_ENTITY_HEADING, g_ct.obj);
    int lo, hi; CtLimits(lo, hi);
    g_casBet = std::max(lo, std::min(hi, g_casBet));
    if (t.game == 0) {
        N(N_FREEZE_ENTITY_POSITION, Me(), 1);
        CtCam(CtAt(0.30f, -1.05f, 2.05f), CtAt(0.36f, -0.10f, 0.95f), 55.f);
        for (int k = 0; k < 2; ++k) LoadAnimDict(k ? "anim_casino_b@amb@casino@games@roulette@table" : "anim_casino_b@amb@casino@games@roulette@dealer");
    } else {
        CtSit();
        CtCam(CtAt(0.20f, -0.66f, 1.58f), CtAt(0.09f, 0.05f, 0.95f), 46.f);
    }
    CtPhase(CT_BET);
    Sound("DLC_VW_CONTINUE", "dlc_vw_table_games_frontend_sounds");
    Log("casino: at table %d (%d)", table, t.game);
}

// ---- cards
static int CtHand(bool mine) { int n = 0; for (CtCard &c : g_ct.cards) if (c.mine == mine) ++n; return n; }
static void CtDealCard(int card, bool mine, bool down, int at) {   // from the shoe to its place in the hand
    static const float SEAT[7][3] = {{0.2325f, -0.1082f, 0.94805f}, {0.23645f, -0.0918f, 0.949f}, {0.2401f, -0.074f, 0.950225f}, {0.244625f, -0.0576f, 0.951125f},
                                     {0.249675f, -0.041275f, 0.95205f}, {0.257575f, -0.0256f, 0.9532f}, {0.2601f, -0.008175f, 0.954375f}};
    static const float DEAL[7][3] = {{0.0436f, 0.21205f, 0.948875f}, {-0.0636f, 0.213825f, 0.9496f}, {-0.0806f, 0.2137f, 0.950225f}, {-0.1006f, 0.21125f, 0.950875f},
                                     {-0.1256f, 0.21505f, 0.951875f}, {-0.1416f, 0.21305f, 0.953f}, {-0.1656f, 0.21205f, 0.954025f}};
    int k = std::min(6, CtHand(mine));
    CtCard c; c.card = card; c.mine = mine; c.down = down; c.at = at;
    c.a = CtAt(0.526f, 0.571f, 0.963f);
    static const float BOX[3][2] = {{-0.137f, 0.1365f}, {-0.004f, 0.110f}, {0.152f, 0.141f}};
    if (g_ct.game == 2) c.b = mine ? CtAt(0.125f + 0.069f * k, 0.013f + 0.0285f * k, 0.9481f) : CtAt(BOX[std::min(k, 2)][0], BOX[std::min(k, 2)][1], 0.9481f);   // the dealer's in the three printed boxes
    else c.b = mine ? CtAt(SEAT[k][0], SEAT[k][1], SEAT[k][2]) : CtAt(DEAL[k][0], DEAL[k][1], DEAL[k][2]);
    c.h = g_ct.heading + (mine ? 22.11f : g_ct.game == 2 ? 18.f * (k - 1) : 0.f);
    g_ct.cards.push_back(c);
}
static void CtCardsTick() {
    for (CtCard &c : g_ct.cards) {
        if (Now() < c.at) continue;
        if (!c.obj) { c.obj = CtProp(CtCardModel(c.card).c_str(), c.a, c.down ? 180.f : 0.f, c.h); Sound("DLC_VW_CARD_DEAL", "dlc_vw_table_games_frontend_sounds"); }
        float k = std::min(1.f, (Now() - c.at) / 330.f), e = 1.f - (1.f - k) * (1.f - k);
        N(N_SET_ENTITY_COORDS_NO_OFFSET, c.obj, c.a.x + (c.b.x - c.a.x) * e, c.a.y + (c.b.y - c.a.y) * e, c.a.z + (c.b.z - c.a.z) * e + 0.05f * std::sin(k * 3.14159f), 0, 0, 0);
    }
}
static void CtTurnUp() { for (CtCard &c : g_ct.cards) if (c.down && c.obj) { c.down = false; N(N_SET_ENTITY_ROTATION, c.obj, 0.f, 0.f, c.h, 2, 1); } }
static void CtBars(bool dealer) {
    RaceBar(0, "CHIPS", CommaNum(g_chips));
    RaceBar(1, g_ct.game == 2 ? "ANTE" : "BET", CommaNum(g_ct.phase == CT_BET ? g_casBet : g_ct.game == 1 ? g_bj.bet : g_tcp.ante));
    if (g_ct.phase < CT_TURN) return;
    if (g_ct.game == 1) {
        RaceBar(3, "YOUR HAND", std::to_string(BJValue(g_bj.me)));
        RaceBar(2, "DEALER", std::to_string(dealer ? BJValue(g_bj.dealer) : BJValue({g_bj.dealer[1]})));
    } else {
        RaceBar(3, "YOUR HAND", FeUpper(PokerName(PokerScore(g_tcp.me))));
        if (dealer) RaceBar(2, "DEALER", FeUpper(PokerName(PokerScore(g_tcp.dealer))));
    }
}
static void CtResult(int win, const std::string &msg) {
    g_ct.win = win; g_ct.msg = msg;
    if (win > 0) CtStack(g_ct.chips, win, 0.36f, -0.24f);
    Sound(win > 0 ? "DLC_VW_WIN_CHIPS" : "DLC_VW_ERROR_MAX", "dlc_vw_table_games_frontend_sounds");
    CtPhase(CT_RESULT);
}
static void CtCardGame() {
    bool ok = JustPressed(201) || NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 2, 201));
    auto hit = [](int c) { return NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 2, c)); };
    int in = Now() - g_ct.at;
    CtCardsTick();
    switch (g_ct.phase) {
    case CT_BET:
        CtBars(false);
        Buttons({{202, "Quit"}, {201, g_ct.game == 2 ? "Place Ante" : "Place Bet"}, {187, "Lower"}, {188, "Raise"}});
        if (in < 300) return;
        if (hit(188)) CtStep(1);
        if (hit(187)) CtStep(-1);
        if (hit(202)) { CtLeave(); return; }
        if (ok) {
            if (g_ct.game == 1) {
                if (!PayChips(g_casBet)) return;
                if (g_deckPos > 40) Shuffle();
                g_bj = BJ(); g_bj.active = true; g_bj.bet = g_casBet;
                g_bj.me = {Draw(), Draw()}; g_bj.dealer = {Draw(), Draw()};
                CtStack(g_ct.chips, g_casBet, 0.278f, -0.257f);
                int t = Now() + 500;
                CtDealCard(g_bj.me[0], true, false, t); CtDealCard(g_bj.dealer[0], false, true, t + 550);
                CtDealCard(g_bj.me[1], true, false, t + 1100); CtDealCard(g_bj.dealer[1], false, false, t + 1650);
            } else {
                TCPDeal(g_casBet);
                if (!g_tcp.active) return;
                CtStack(g_ct.chips, g_casBet, 0.2485f, -0.125f);
                int t = Now() + 500;
                for (int k = 0; k < 3; ++k) { CtDealCard(g_tcp.me[k], true, false, t + 800 * k); CtDealCard(g_tcp.dealer[k], false, true, t + 400 + 800 * k); }
            }
            Sound("DLC_VW_BET_MAX", "dlc_vw_table_games_frontend_sounds");
            CtDealer(g_ct.game == 1 ? "deal_card_player_02" : "deck_deal_p02");
            CtPhase(CT_DEAL);
        }
        return;
    case CT_DEAL:
        CtBars(false);
        if (in < 500 + 2700) return;
        if (g_ct.game == 1 && (BJValue(g_bj.me) == 21 || BJValue(g_bj.dealer) == 21)) CtPhase(CT_DEALER); else CtPhase(CT_TURN);
        return;
    case CT_TURN:
        CtBars(false);
        if (g_ct.game == 1) {
            std::vector<std::pair<int, std::string>> keys = {{203, "Stand"}, {201, "Hit"}};
            bool can = g_bj.me.size() == 2 && g_chips >= g_bj.bet;
            if (can) keys.push_back({204, "Double Down"});
            Buttons(keys);
            if (in < 250) return;
            bool dbl = can && hit(204);
            if (ok || dbl) {
                if (dbl) { PayChips(g_bj.bet); CtStack(g_ct.chips, g_bj.bet, 0.32f, -0.275f); g_bj.bet *= 2; }
                g_bj.me.push_back(Draw());
                CtDealCard(g_bj.me.back(), true, false, Now() + 200);
                CtDealer("hit_card_player_02");
                g_ct.at = Now() + 500;
                if (dbl || BJValue(g_bj.me) >= 21) CtPhase(CT_DEALER);
            } else if (hit(203)) { Sound("DLC_VW_CONTINUE", "dlc_vw_table_games_frontend_sounds"); CtPhase(CT_DEALER); }
        } else {
            Buttons({{203, "Fold"}, {201, "Play (" + CommaNum(g_tcp.ante) + ")"}});
            if (in < 250) return;
            bool fold = hit(203);
            if ((ok && g_chips >= g_tcp.ante) || fold) {
                g_ct.from = g_chips; g_ct.step = 0;
                if (!fold) CtStack(g_ct.chips, g_tcp.ante, 0.288f, -0.220f);
                g_ct.msg = fold ? "fold" : "play";
                CtPhase(CT_DEALER);
            } else if (ok) { Notify("~r~Not enough chips.~s~"); }
        }
        return;
    case CT_DEALER: {   // the hole card, then the dealer draws to 17
        if (in < 900) { CtBars(false); return; }
        if (!g_ct.step) { CtTurnUp(); Sound("DLC_VW_CARD_DEAL", "dlc_vw_table_games_frontend_sounds"); CtDealer(g_ct.game == 1 ? "turn_card" : "reveal_self"); g_ct.step = 1; g_ct.at = Now(); CtBars(true); return; }
        CtBars(true);
        if (g_ct.game == 1) {
            int p = BJValue(g_bj.me);
            bool natural = g_bj.me.size() == 2 && p == 21;
            if (p <= 21 && !natural && BJValue(g_bj.dealer) < 17) {
                g_bj.dealer.push_back(Draw());
                CtDealCard(g_bj.dealer.back(), false, false, Now()); CtDealer("deal_card_self");
                g_ct.at = Now(); return;
            }
            int before = g_chips;
            g_quiet = true; BJFinish(); g_quiet = false;
            CtResult(g_chips - before, g_bj.last.substr(0, g_bj.last.find(" |")));
        } else {
            int before = g_ct.from;
            g_quiet = true; TCPResolve(g_ct.msg == "play"); g_quiet = false;
            int stake = g_ct.msg == "play" ? g_tcp.ante : 0;
            CtResult(g_chips - before + stake, g_tcp.last.substr(0, g_tcp.last.find(" |")));
        }
        return;
    }
    case CT_RESULT: {
        CtBars(true);
        int stake = g_ct.game == 1 ? g_bj.bet : g_tcp.ante * 2, won = g_ct.win - stake;
        Subtitle(g_ct.msg + (won > 0 ? ".  ~g~+" + CommaNum(won) + " chips" : g_ct.win ? ".  Your bet is returned." : "."), 200);
        Buttons({{201, "Continue"}});
        if ((in > 400 && ok) || in > 5000) { CtClear(); CtDealer(g_ct.game == 1 ? "retrieve_own_cards_and_remove" : "cards_collect_p02"); CtPhase(CT_BET); }
        return;
    }
    }
}

// ---- roulette
static const int CT_WHEEL[38] = {-1, 27, 10, 25, 29, 12, 8, 19, 31, 18, 6, 21, 33, 16, 4, 23, 35, 14, 2, 0, 28, 9, 26, 30, 11, 7, 20, 32, 17, 5, 22, 34, 15, 3, 24, 36, 13, 1};   // exit_1..38
struct CtCell { int kind, number; float x, y, w, h; const char *name; };
static std::vector<CtCell> &CtCells() {
    static std::vector<CtCell> v;
    if (!v.empty()) return v;
    const float X = -0.057f, Y = -0.192f, DX = 0.081f, DY = 0.167f;
    for (int n = 1; n <= 36; ++n) v.push_back({0, n, X + DX * ((n - 1) / 3), Y + DY * ((n - 1) % 3), DX, DY, ""});
    v.push_back({0, 0, X - DX, Y + DY * 0.25f, DX, DY * 1.5f, ""});
    v.push_back({0, -1, X - DX, Y + DY * 1.75f, DX, DY * 1.5f, ""});
    for (int c = 0; c < 3; ++c) v.push_back({10 + c, 0, X + DX * 12, Y + DY * c, DX, DY, "2 to 1"});
    static const char *D[3] = {"1st 12", "2nd 12", "3rd 12"}, *O[6] = {"1 to 18", "Even", "Red", "Black", "Odd", "19 to 36"};
    static const int K[6] = {5, 4, 1, 2, 3, 6};
    for (int d = 0; d < 3; ++d) v.push_back({7 + d, 0, X + DX * (1.5f + 4 * d), Y - 0.117f, DX * 4, 0.066f, D[d]});
    for (int o = 0; o < 6; ++o) v.push_back({K[o], 0, X + DX * (0.5f + 2 * o), Y - 0.196f, DX * 2, 0.088f, O[o]});
    return v;
}
static bool CtCovers(int kind, int number, int n) {   // does this bet cover the number n (-1 is 00)
    if (kind == 0) return n == number;
    if (n <= 0) return false;
    switch (kind) {
    case 1: return IsRed(n); case 2: return !IsRed(n); case 3: return n % 2 == 1; case 4: return n % 2 == 0;
    case 5: return n <= 18; case 6: return n >= 19;
    case 7: case 8: case 9: return (n - 1) / 12 == kind - 7;
    default: return (n - 1) % 3 == kind - 10;
    }
}
static void CtQuad(const CtCell &c, int r, int g, int b, int a) {
    const float z = 0.9462f, x = c.w * 0.47f, y = c.h * 0.47f;
    Vec3 p = CtAt(c.x - x, c.y - y, z), q = CtAt(c.x + x, c.y - y, z), s = CtAt(c.x + x, c.y + y, z), t = CtAt(c.x - x, c.y + y, z);
    N(N_DRAW_POLY, p.x, p.y, p.z, q.x, q.y, q.z, s.x, s.y, s.z, r, g, b, a);
    N(N_DRAW_POLY, p.x, p.y, p.z, s.x, s.y, s.z, t.x, t.y, t.z, r, g, b, a);
}
static std::string CtNumber(int n) { return n == -1 ? "~g~00" : n == 0 ? "~g~0" : std::string(IsRed(n) ? "~r~" : "~s~") + std::to_string(n); }
static int CtTotal() { int t = 0; for (CtBet &b : g_ct.bets) t += b.amount; return t; }
static void CtBetTake(CtBet &b) { for (int &o : b.chips) DeleteEntity(o); b.chips.clear(); }
static void CtBallHome() {   // every clip of the ball starts at the wheel's axis
    int b = N<int>(N_GET_ENTITY_BONE_INDEX_BY_NAME, g_ct.obj, "Roulette_Wheel");
    Vec3 w = b >= 0 ? N<Vec3>(N_GET_WORLD_POSITION_OF_ENTITY_BONE, g_ct.obj, b) : CtAt(-0.73f, 0.22f, 0.95f);
    N(N_SET_ENTITY_COORDS_NO_OFFSET, g_ct.ball, w.x, w.y, w.z, 0, 0, 0);
    N(N_SET_ENTITY_ROTATION, g_ct.ball, 0.f, 0.f, g_ct.heading + 90.f, 2, 0);
}
static void CtRoulette() {
    auto hit = [](int c) { return NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 2, c)); };
    auto &cells = CtCells();
    int in = Now() - g_ct.at;
    const char *D = "anim_casino_b@amb@casino@games@roulette@table";
    RaceBar(0, "CHIPS", CommaNum(g_chips));
    RaceBar(1, "TOTAL BET", CommaNum(CtTotal()));
    if (g_ct.phase == CT_BET) {
        RaceBar(2, "CHIP", CommaNum(g_casBet));
        if (g_ctRolled) RaceBar(3, "LAST", CtNumber(g_ct.number));
        CtCell &c = cells[g_ct.cell];
        for (const CtCell &o : cells) if (!o.kind && (c.kind || c.number != o.number) && CtCovers(c.kind, c.number, o.number)) CtQuad(o, 255, 255, 255, 60);
        CtQuad(c, 255, 220, 90, 130);
        std::vector<std::pair<int, std::string>> keys = {{202, "Quit"}, {201, "Place Bet"}, {204, "Change Chip"}, {194, "Remove Bet"}};
        if (!g_ct.bets.empty()) keys.push_back({203, "Spin"});
        Buttons({keys.begin(), keys.end()});
        if (in < 300) return;
        float dx = (hit(190) ? 1.f : 0.f) - (hit(189) ? 1.f : 0.f), dy = (hit(188) ? 1.f : 0.f) - (hit(187) ? 1.f : 0.f);
        if (dx || dy) {   // the nearest cell that way
            int best = -1; float bd = 1e9f;
            for (int i = 0; i < (int)cells.size(); ++i) {
                float x = cells[i].x - c.x, y = cells[i].y - c.y, along = x * dx + y * dy, off = std::fabs(x * dy) + std::fabs(y * dx);
                if (i == g_ct.cell || along < 0.03f) continue;
                float d = along + off * 2.2f;
                if (d < bd) { bd = d; best = i; }
            }
            if (best >= 0) { g_ct.cell = best; Sound("DLC_VW_BET_HIGHLIGHT", "dlc_vw_table_games_frontend_sounds"); }
            return;
        }
        CtBet *mine = nullptr;
        for (CtBet &b : g_ct.bets) if (b.kind == c.kind && b.number == c.number) mine = &b;
        int lo, hi; CtLimits(lo, hi);
        if (hit(201)) {
            if (CtTotal() + g_casBet > hi * 4) { Notify("That is the table's limit."); return; }
            if (!PayChips(g_casBet)) return;
            if (!mine) { CtBet b; b.kind = c.kind; b.number = c.number; g_ct.bets.push_back(b); mine = &g_ct.bets.back(); }
            mine->amount += g_casBet;
            CtBetTake(*mine); CtStack(mine->chips, mine->amount, c.x, c.y, 0.9465f);
            Sound("DLC_VW_BET_UP", "dlc_vw_table_games_frontend_sounds");
        } else if (hit(204)) { int was = g_casBet; CtStep(1); if (g_casBet == was) g_casBet = lo; }
        else if (hit(194) && mine) {   // (Backspace; Esc quits)
            WinChips(mine->amount); CtBetTake(*mine);
            g_ct.bets.erase(g_ct.bets.begin() + (mine - g_ct.bets.data()));
            Sound("DLC_VW_BET_DOWN", "dlc_vw_table_games_frontend_sounds");
        } else if (hit(200)) { for (CtBet &b : g_ct.bets) WinChips(b.amount); CtLeave(); }
        else if (hit(203) && !g_ct.bets.empty()) {
            g_ct.number = CT_WHEEL[Rand(38)];
            CtDealer("no_more_bets"); Sound("DLC_VW_RULES", "dlc_vw_table_games_frontend_sounds");
            CtPhase(CT_SPIN);
        }
        return;
    }
    if (g_ct.phase == CT_SPIN) {   // the wheel and the ball: intro, loop, and the exit that ends on the number
        if (g_ct.step == 0) {
            Subtitle("No more bets.", 1500);
            if (in < 1300) return;
            int b = N<int>(N_GET_ENTITY_BONE_INDEX_BY_NAME, g_ct.obj, "Roulette_Wheel");
            Vec3 w = b >= 0 ? N<Vec3>(N_GET_WORLD_POSITION_OF_ENTITY_BONE, g_ct.obj, b) : CtAt(-0.73f, 0.22f, 0.95f);
            Vec3 cam = CtAt(-0.55f, -0.45f, 1.75f);
            CtCam(cam, w, 42.f);
            CtDealer("spin_wheel");
            g_ct.ball = CtProp("vw_prop_roulette_ball", w, 0.f, g_ct.heading + 90.f);
            N(N_FREEZE_ENTITY_POSITION, g_ct.ball, 0);   // its animation moves the whole entity
            if (LoadAnimDict(D)) { N(N_PLAY_ENTITY_ANIM, g_ct.ball, "intro_ball", D, 1000.f, 0, 1, 1, 0.f, 136704); N(N_PLAY_ENTITY_ANIM, g_ct.obj, "intro_wheel", D, 1000.f, 0, 1, 1, 0.f, 136704); }
            N(N_FORCE_ENTITY_AI_AND_ANIMATION_UPDATE, g_ct.ball);
            g_ct.step = 1; g_ct.at = Now();
        } else if (g_ct.step == 1 && in > 2200) {
            Vec3 bp = Pos(g_ct.ball); Log("roulette: ball %d at %.2f %.2f %.2f", g_ct.ball, bp.x, bp.y, bp.z);
            CtBallHome();
            N(N_PLAY_ENTITY_ANIM, g_ct.ball, "loop_ball", D, 1000.f, 0, 1, 0, 0.f, 136704); N(N_PLAY_ENTITY_ANIM, g_ct.obj, "loop_wheel", D, 1000.f, 0, 1, 0, 0.f, 136704);
            g_ct.step = 2; g_ct.at = Now();
        } else if (g_ct.step == 2 && in > 3500) {
            int k = 1; while (k < 38 && CT_WHEEL[k - 1] != g_ct.number) ++k;
            std::string e = "exit_" + std::to_string(k);
            CtBallHome();
            N(N_PLAY_ENTITY_ANIM, g_ct.ball, (e + "_ball").c_str(), D, 1000.f, 0, 1, 0, 0.f, 136704); N(N_PLAY_ENTITY_ANIM, g_ct.obj, (e + "_wheel").c_str(), D, 1000.f, 0, 1, 0, 0.f, 136704);
            float len = N<float>(N_GET_ANIM_DURATION, D, (e + "_ball").c_str());
            g_ct.win = (int)(std::max(3.f, std::min(14.f, len)) * 1000.f);
            g_ct.step = 3; g_ct.at = Now();
        } else if (g_ct.step == 3 && in > g_ct.win) {
            int win = 0, n = g_ct.number;
            for (CtBet &b : g_ct.bets) if (CtCovers(b.kind, b.number, n)) win += b.amount * (b.kind == 0 ? 36 : b.kind <= 6 ? 2 : 3);
            int stake = CtTotal();
            WinChips(win);
            g_ct.win = win; g_ct.lastBet = stake;
            g_ctRolled = true;
            Sound(win ? "DLC_VW_WIN_CHIPS" : "DLC_VW_ERROR_MAX", "dlc_vw_table_games_frontend_sounds");
            Save();
            CtPhase(CT_RESULT);
        }
        return;
    }
    if (g_ct.phase == CT_RESULT) {
        RaceBar(2, "NUMBER", CtNumber(g_ct.number), true);
        int won = g_ct.win - g_ct.lastBet;
        Subtitle(std::string(g_ct.number <= 0 ? "~g~" : IsRed(g_ct.number) ? "~r~" : "") + (g_ct.number == -1 ? "00" : std::to_string(g_ct.number)) + "~s~" +
                 (g_ct.number <= 0 ? "" : IsRed(g_ct.number) ? ", red" : ", black") + (g_ct.win ? ".  ~g~You win " + CommaNum(g_ct.win) + " chips" : "."), 200);
        (void)won;
        if (in < 3200 && !(in > 600 && hit(201))) return;
        for (CtBet &b : g_ct.bets) CtBetTake(b);
        g_ct.bets.clear(); DeleteEntity(g_ct.ball);
        CtDealer("clear_chips_zone1");
        CtCam(CtAt(0.30f, -1.05f, 2.05f), CtAt(0.36f, -0.10f, 0.95f), 55.f);
        CtPhase(CT_BET);
    }
}

// ---- slot machines: the machine's reels (16 places of 22.5 degrees each)
// what is on each place (seen in the game; the same order on the eight machines) and the table of prizes printed on them,
// times the bet: one of the machine's own symbol x2, two x5, three x500; cherries x25, plums x50, melons x75, bells x100,
// sevens x250, the jackpot x1000
enum { SL_OWN, SL_CHERRY, SL_PLUM, SL_MELON, SL_BELL, SL_SEVEN, SL_JACKPOT };
static const int CT_REEL[16] = {SL_SEVEN, SL_PLUM, SL_CHERRY, SL_MELON, SL_OWN, SL_JACKPOT, SL_CHERRY, SL_BELL, SL_SEVEN, SL_PLUM, SL_MELON, SL_OWN, SL_PLUM, SL_BELL, SL_CHERRY, SL_OWN};
static const int CT_PAY[7] = {500, 25, 50, 75, 100, 250, 1000};
static int CtSlotPay(const int *stop) {
    int a = CT_REEL[stop[0]], b = CT_REEL[stop[1]], c = CT_REEL[stop[2]], own = (a == SL_OWN) + (b == SL_OWN) + (c == SL_OWN);
    return a == b && b == c ? CT_PAY[a] : own == 2 ? 5 : own == 1 ? 2 : 0;
}
static void CtSlotDraw(int *stop) {   // the machine gives back about 96 % in the long run
    int r = Rand(100000), want = -1, own = 0;
    if (r < 1) want = SL_JACKPOT; else if (r < 4) want = SL_OWN; else if (r < 12) want = SL_SEVEN; else if (r < 42) want = SL_BELL; else if (r < 92) want = SL_MELON;
    else if (r < 292) want = SL_PLUM; else if (r < 892) want = SL_CHERRY; else if (r < 4892) own = 2; else if (r < 24892) own = 1;
    int pay = want >= 0 ? CT_PAY[want] : own == 2 ? 5 : own == 1 ? 2 : 0;
    do for (int k = 0; k < 3; ++k) do stop[k] = Rand(16); while (want >= 0 && CT_REEL[stop[k]] != want);
    while (CtSlotPay(stop) != pay);
}
static int g_ctCal = -1;   // test: "casreel n"
static const float CT_REELX[3] = {-0.115f, 0.005f, 0.125f};
static std::string g_ctSlot;   // the machine's model
static void CtReel(int k, float rx, bool blur) {
    int &o = blur ? g_ct.blur[k] : g_ct.reels[k];
    if (!o) {
        std::string m = g_ctSlot; if (blur) m.back() = 'b';
        o = CtProp((m + "_reels").c_str(), CtAt(CT_REELX[k], 0.047f, 1.106f), rx, g_ct.heading);
    }
    int other = blur ? g_ct.reels[k] : g_ct.blur[k];
    if (Exists(other)) N(N_SET_ENTITY_VISIBLE, other, 0, 0);
    if (Exists(o)) { N(N_SET_ENTITY_VISIBLE, o, 1, 0); N(N_SET_ENTITY_ROTATION, o, rx, 0.f, g_ct.heading, 2, 1); }
}
static void CasinoSlotAt(int obj, const char *model) {
    g_ct = {};
    g_ct.game = 3; g_ct.obj = obj; g_ct.stood = Pos(Me()); g_ctSlot = model;
    g_ct.heading = N<float>(N_GET_ENTITY_HEADING, obj);
    N(N_FREEZE_ENTITY_POSITION, Me(), 1);
    N(N_SET_ENTITY_VISIBLE, Me(), 0, 0);
    CtCam(CtAt(0.f, -0.95f, 1.35f), CtAt(0.f, 0.05f, 1.12f), 50.f);
    for (int k = 0; k < 3; ++k) { g_ct.stop[k] = Rand(16); CtReel(k, g_ct.stop[k] * 22.5f, false); }
    if (g_casBet < 5 || g_casBet > 2500) g_casBet = 25;
    CtPhase(CT_BET);
}
static void CtSlots() {
    static const int BET[] = {5, 25, 100, 500, 2500};
    auto hit = [](int c) { return NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 2, c)); };
    int in = Now() - g_ct.at;
    if (g_ctCal >= 0) { for (int k = 0; k < 3; ++k) CtReel(k, (g_ctCal + k) % 16 * 22.5f, false); g_ctCal = -1; }
    RaceBar(0, "CHIPS", CommaNum(g_chips));
    RaceBar(1, "BET", CommaNum(g_casBet));
    if (g_ct.phase == CT_BET || g_ct.phase == CT_RESULT) {
        if (g_ct.phase == CT_RESULT) {
            if (g_ct.win) RaceBar(2, "WIN", "~g~" + CommaNum(g_ct.win), true);
            if (in > 4000) CtPhase(CT_BET);
        }
        Buttons({{202, "Quit"}, {201, "Spin"}, {187, "Lower"}, {188, "Raise"}});
        if (in < 300) return;
        int k = 0; while (k < 4 && BET[k] < g_casBet) ++k;
        if (hit(188)) { g_casBet = BET[std::min(4, k + 1)]; Sound("DLC_VW_BET_UP", "dlc_vw_table_games_frontend_sounds"); }
        if (hit(187)) { g_casBet = BET[std::max(0, k - 1)]; Sound("DLC_VW_BET_DOWN", "dlc_vw_table_games_frontend_sounds"); }
        if (hit(202)) { CtLeave(); return; }
        if (hit(201)) {
            if (!PayChips(g_casBet)) return;
            Sound("start_spin", "dlc_vw_casino_slot_machine_ak_player_sounds");
            CtSlotDraw(g_ct.stop);
            CtPhase(CT_SPIN);
        }
        return;
    }
    // spinning: each reel stops in its turn
    static const int STOP[3] = {1500, 2100, 2700};
    for (int r = 0; r < 3; ++r) {
        if (in < STOP[r]) CtReel(r, std::fmod(in * 1.4f + r * 90.f, 360.f), true);
        else if (!(g_ct.step >> r & 1)) { g_ct.step |= 1 << r; CtReel(r, g_ct.stop[r] * 22.5f, false); Sound("wheel_stop_clunk", "dlc_vw_casino_slot_machine_ak_player_sounds"); }
    }
    if (in < STOP[2] + 350) return;
    g_ct.win = g_casBet * CtSlotPay(g_ct.stop);
    WinChips(g_ct.win);
    Sound(g_ct.win ? (g_ct.win >= g_casBet * 25 ? "jackpot" : "small_win") : "no_win", "dlc_vw_casino_slot_machine_ak_player_sounds");
    Save();
    CtPhase(CT_RESULT);
}

// ---- Inside Track: the game's own console, HORSE_RACING_CONSOLE (its script's functions: SHOW_SCREEN 0 main, 1 pick a horse,
// 3 bet, 5 race, 6 finish, 7 results, 9 rules; buttons 1 single event, 2..7 horses, 8 / 9 bet up / down, 10 place, 12 cancel,
// 13 play again, 15 rules)
static struct { int mv = 0, horse = 0, screen = 0, rv = 0, racedAt = 0; bool main = false; int order[6] = {0}; int odds[6] = {0}; float mx = 0.f, my = 0.f; int pickMain = 0; } g_it;
// the Main Event: one race every five minutes, the same one for everybody (its horses and its result come from the clock)
static struct { long long race = 0; int horse = 0, bet = 0, odds = 0; bool shown = false; } g_mainBet;
static const int MAIN_EVERY = 300;
static long long MainRace() { return (long long)std::time(nullptr) / MAIN_EVERY; }
static int MainLeft() { return MAIN_EVERY - (int)((long long)std::time(nullptr) % MAIN_EVERY); }
static uint32_t ItSeed(uint32_t &s) { s = s * 1664525u + 1013904223u; return s >> 8; }
static void ItOrder(const int *odds, int *order, uint32_t seed) {   // first, second... each by its odds among those left
    float w[6], tot = 0.f;
    for (int i = 0; i < 6; ++i) { w[i] = 1.f / (odds[i] + 1); tot += w[i]; }
    std::vector<int> left = {0, 1, 2, 3, 4, 5};
    for (int p = 0; p < 6; ++p) {
        float r = ItSeed(seed) % 10000 / 10000.f * tot; size_t k = 0;
        while (k + 1 < left.size() && r >= w[left[k]]) r -= w[left[k++]];
        order[p] = left[k] + 1; tot -= w[left[k]]; left.erase(left.begin() + k);
    }
}
static void ItOdds(uint32_t s, int *odds) {   // two favourites, two in the middle, two outsiders; the odds always favour the house a little
    float tot = 0.f;
    while (tot < 1.02f) {
        tot = 0.f;
        for (int i = 0; i < 6; ++i) { odds[i] = i < 2 ? 1 + ItSeed(s) % 4 : i < 4 ? 5 + ItSeed(s) % 8 : 13 + ItSeed(s) % 18; tot += 1.f / (odds[i] + 1); }
    }
    for (int i = 5; i > 0; --i) std::swap(odds[i], odds[ItSeed(s) % (i + 1)]);
}
static void MainOdds(long long race, int *odds) { ItOdds((uint32_t)(race * 2654435761u), odds); }
static void MainOrder(long long race, int *order) { int o[6]; MainOdds(race, o); ItOrder(o, order, (uint32_t)(race * 40503u + 77u)); }
static void ItCall(const char *method, const std::vector<CelArg> &args = {}) {
    if (!NB(N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, g_it.mv, method))) return;
    for (const CelArg &a : args) FeArg(a);
    N(N_END_SCALEFORM_MOVIE_METHOD);
}
static void ItScreen(int s) {   // the arrow starts on the button you would press
    g_it.screen = s; ItCall("SHOW_SCREEN", {CelI(s)});
    if (s <= 4) ItCall("SET_MOUSE_INPUT", {CelF(s == 0 ? 0.75f : s <= 2 ? 0.17f : 0.665f), CelF(s == 0 ? 0.84f : s <= 2 ? 0.31f : 0.73f)});
}
static void ItBet() {
    int max = std::min(10000, g_chips);
    g_casBet = std::max(100, std::min(std::max(100, max), g_casBet / 100 * 100));
    int h = g_it.horse;
    ItCall("SET_BETTING_VALUES", {CelI(h), CelI(g_casBet), CelI(g_chips), CelI(h ? g_casBet * (g_it.odds[h - 1] + 1) : 0)});
}
static void ItHorses(bool main) {   // six horses with their silks (Online draws them from a list of about a hundred)
    static const int COLOUR[][4] = {{15553363, 5474797, 9858144, 4671302}, {16724530, 3684408, 14807026, 16777215}, {13560920, 15582764, 16770746, 7500402},
        {16558591, 5090807, 10446437, 7493977}, {5090807, 16558591, 3815994, 9393493}, {16269415, 16767010, 10329501, 16777215}, {2263807, 16777215, 9086907, 3815994},
        {4879871, 16715535, 3815994, 16777215}, {16777215, 2263807, 16769737, 15197642}, {16338779, 16777215, 11166563, 6974058}};
    uint32_t seed = (uint32_t)MainRace() * 7919u;
    if (main) MainOdds(MainRace(), g_it.odds); else ItOdds((uint32_t)Rand(1 << 30), g_it.odds);
    int first = main ? ItSeed(seed) % 10 : Rand(10), name = main ? ItSeed(seed) % 15 : Rand(15);
    g_it.main = main; g_it.horse = 0;
    for (int i = 0; i < 6; ++i) {
        const int *c = COLOUR[(first + i) % 10];
        char l[16]; std::snprintf(l, sizeof l, "ITH_NAME_%03d", 1 + (name * 6 + i) % 100);
        ItCall("SET_HORSE", {CelI(i + 1), CelS(FeText(l, HORSES[i])), CelS(std::to_string(g_it.odds[i]) + "/1"), CelI(c[0]), CelI(c[1]), CelI(c[2]), CelI(c[3])});
    }
}
static void CasinoTrack() {
    g_ct = {};
    g_ct.game = 4; g_ct.stood = Pos(Me()); g_ct.obj = Me();
    g_it = {};
    g_it.mv = N<int>(N_REQUEST_SCALEFORM_MOVIE, "HORSE_RACING_CONSOLE");
    for (int i = 0; i < 100 && !NB(N<int>(N_HAS_SCALEFORM_MOVIE_LOADED, g_it.mv)); ++i) Wait(30);
    N(N_FREEZE_ENTITY_POSITION, Me(), 1);
    ItCall("SET_MAIN_EVENT_IN_PROGRESS", {CelB(false)});
    ItHorses(false);
    if (g_casBet < 100) g_casBet = 100;
    ItBet();
    ItScreen(0);
    g_it.mx = N<float>(N_GET_DISABLED_CONTROL_NORMAL, 2, 239); g_it.my = N<float>(N_GET_DISABLED_CONTROL_NORMAL, 2, 240);
    CtPhase(CT_BET);
}
static void ItStart(bool main) {
    if (main) MainOrder(g_mainBet.race, g_it.order);
    else {
        if (!PayChips(g_casBet)) { ItCall("SHOW_ERROR", {CelS("INSIDE TRACK"), CelS("Not enough chips.")}); g_it.screen = 8; return; }
        ItOrder(g_it.odds, g_it.order, (uint32_t)Rand(1 << 30));
    }
    g_it.main = main;
    ItCall("SET_RACE_TYPE", {CelB(!main)});
    ItCall("START_RACE", {CelF(15000.f), CelI(Rand(1000)), CelI(g_it.order[0]), CelI(g_it.order[1]), CelI(g_it.order[2]), CelI(g_it.order[3]), CelI(g_it.order[4]), CelI(g_it.order[5]), CelF(0.f)});
    g_it.screen = 5; g_it.racedAt = Now(); g_it.rv = 0;
    Sound("race_loop", "dlc_vw_casino_inside_track_betting_single_event_sounds");
    CtPhase(CT_SPIN);
}
static void CtTrack() {
    auto hit = [](int c) { return NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 2, c)); };
    int in = Now() - g_ct.at;
    N(N_HIDE_HUD_AND_RADAR_THIS_FRAME);
    N(N_DRAW_SCALEFORM_MOVIE_FULLSCREEN, g_it.mv, 255, 255, 255, 255, 0);
    if (g_ct.phase == CT_SPIN) {   // the race is on: its own movie says when it is over
        if (in < 14000) return;
        if (!g_it.rv && N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, g_it.mv, "GET_RACE_IS_COMPLETE")) g_it.rv = N<int>(N_END_SCALEFORM_MOVIE_METHOD_RETURN_VALUE);
        if (!g_it.rv || !NB(N<int>(N_IS_SCALEFORM_MOVIE_METHOD_RETURN_VALUE_READY, g_it.rv))) return;
        bool over = NB(N<int>(N_GET_SCALEFORM_MOVIE_METHOD_RETURN_VALUE_BOOL, g_it.rv)); g_it.rv = 0;
        if (!over && in < 32000) return;
        int pay = g_it.main ? (g_it.order[0] == g_mainBet.horse ? g_mainBet.bet * (g_mainBet.odds + 1) : 0) : g_it.order[0] == g_it.horse ? g_casBet * (g_it.odds[g_it.horse - 1] + 1) : 0;
        if (g_it.main) g_mainBet = {};
        WinChips(pay); Save();
        ItBet();
        ItScreen(7);
        Sound(pay ? "race_win" : "race_loss", "dlc_vw_casino_inside_track_betting_single_event_sounds");
        g_ct.win = pay; CtPhase(CT_RESULT);
        return;
    }
    static int clock = 0;
    if (Now() - clock > 500) {   // the Main Event's countdown; at zero the race runs for those who bet on it
        clock = Now();
        ItCall("SET_COUNTDOWN", {CelI(MainLeft())});
        if (g_mainBet.horse && MainRace() > g_mainBet.race) { ItHorses(true); ItStart(true); return; }
        if (g_it.main && g_it.pickMain && MainRace() != g_it.pickMain) { g_it.pickMain = 0; ItHorses(false); ItBet(); ItScreen(0); }   // it started without you
    }
    Buttons({{202, "Quit"}, {201, "Select"}});
    if (g_ct.phase == CT_RESULT && in < 6000 && g_ct.win) Subtitle("~g~You win " + CommaNum(g_ct.win) + " chips.", 200);
    float mx = N<float>(N_GET_DISABLED_CONTROL_NORMAL, 2, 239), my = N<float>(N_GET_DISABLED_CONTROL_NORMAL, 2, 240);
    if (std::fabs(mx - g_it.mx) + std::fabs(my - g_it.my) > 0.002f) { g_it.mx = mx; g_it.my = my; ItCall("SET_MOUSE_INPUT", {CelF(mx), CelF(my)}); }
    for (int k : {187, 188, 189, 190}) if (hit(k)) ItCall("SET_INPUT_EVENT", {CelI(k)});
    if (in > 300 && hit(202)) {
        if (g_it.screen == 0) { N(N_SET_SCALEFORM_MOVIE_AS_NO_LONGER_NEEDED, &g_it.mv); CtLeave(); return; }
        ItScreen(g_it.screen == 3 ? 1 : g_it.screen == 4 ? 2 : 0); CtPhase(CT_BET); Sound("BACK", "HUD_FRONTEND_DEFAULT_SOUNDSET");
        return;
    }
    if (in > 300 && (hit(201) || hit(237))) {
        ItCall("SET_INPUT_EVENT", {CelI(201)});
        if (N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, g_it.mv, "GET_CURRENT_SELECTION")) g_it.rv = N<int>(N_END_SCALEFORM_MOVIE_METHOD_RETURN_VALUE);
        return;
    }
    if (!g_it.rv || !NB(N<int>(N_IS_SCALEFORM_MOVIE_METHOD_RETURN_VALUE_READY, g_it.rv))) return;
    int b = N<int>(N_GET_SCALEFORM_MOVIE_METHOD_RETURN_VALUE_INT, g_it.rv); g_it.rv = 0;
    Log("inside track: screen %d button %d", g_it.screen, b);
    if (b >= 2 && b <= 7) { g_it.horse = b - 1; ItBet(); if (g_it.screen == 1 || g_it.screen == 2) ItScreen(g_it.screen + 2); Sound("click_horse", "dlc_vw_casino_inside_track_betting_single_event_sounds"); }
    else if (b == 1) { ItHorses(false); ItBet(); ItScreen(1); }
    else if (b == 0 && g_it.screen == 0) {
        if (g_mainBet.horse) { ItCall("SHOW_ERROR", {CelS("MAIN EVENT"), CelS("Your bet is placed: " + CommaNum(g_mainBet.bet) + " chips on number " + std::to_string(g_mainBet.horse) + ". The race starts when the countdown ends.")}); g_it.screen = 8; }
        else { g_it.pickMain = (int)MainRace(); ItHorses(true); ItBet(); ItScreen(2); }
    }
    else if (b == 15) ItScreen(9);
    else if (b == 8 || b == 9) { g_casBet += (b == 8 ? 1 : -1) * (g_casBet + (b == 8 ? 0 : -1) >= 1000 ? 500 : 100); ItBet(); Sound(b == 8 ? "DLC_VW_BET_UP" : "DLC_VW_BET_DOWN", "dlc_vw_table_games_frontend_sounds"); }
    else if (b == 10) {
        if (g_it.screen == 3 && g_it.horse) ItStart(false);
        else if (g_it.screen == 4 && g_it.horse && PayChips(g_casBet)) {
            g_mainBet = {MainRace(), g_it.horse, g_casBet, g_it.odds[g_it.horse - 1], false}; g_it.pickMain = 0; Save();
            ItHorses(false); ItBet(); ItScreen(0); Sound("DLC_VW_BET_MAX", "dlc_vw_table_games_frontend_sounds");
        }
    }
    else if (b == 12) ItScreen(g_it.screen == 3 ? 1 : g_it.screen == 4 ? 2 : 0);
    else if (b == 13) { bool again = !g_it.main; ItHorses(false); ItBet(); ItScreen(again ? 1 : 0); CtPhase(CT_BET); }
}

// every frame while you play; false when you are not at a game
static bool CasinoTableTick() {
    if (g_mainBet.horse && MainRace() > g_mainBet.race && g_ct.game != 4) {   // you left the console before the Main Event ran
        int order[6]; MainOrder(g_mainBet.race, order);
        int pay = order[0] == g_mainBet.horse ? g_mainBet.bet * (g_mainBet.odds + 1) : 0;
        WinChips(pay); Save();
        Notify("~b~Inside Track~s~: number " + std::to_string(order[0]) + " won the Main Event. " + (pay ? "~g~+" + CommaNum(pay) + " chips~s~" : "You bet on number " + std::to_string(g_mainBet.horse) + "."));
        g_mainBet = {};
    }
    if (g_ct.phase == CT_OFF) return false;
    if (!Exists(g_ct.obj) || Dead(Me()) || g_menuOpen || Dist(Pos(Me()), g_ct.stood) > 8.f) { CtLeave(); return false; }
    N(N_DISABLE_ALL_CONTROL_ACTIONS, 0);
    N(N_DISABLE_CONTROL_ACTION, 2, 199, 1); N(N_DISABLE_CONTROL_ACTION, 2, 200, 1);
    N(N_HIDE_HUD_COMPONENT_THIS_FRAME, 9); N(N_HIDE_HUD_COMPONENT_THIS_FRAME, 7); N(N_HIDE_HUD_COMPONENT_THIS_FRAME, 6);
    g_noPauseUntil = Now() + 400;
    if (g_ct.game < 3) N(N_SET_ENTITY_LOCALLY_INVISIBLE, Me());   // the head and the hat are not in the camera's way; the others still see you there
    if (g_ct.game == 0) CtRoulette(); else if (g_ct.game == 3) CtSlots(); else if (g_ct.game == 4) CtTrack(); else CtCardGame();
    return g_ct.phase != CT_OFF;
}
