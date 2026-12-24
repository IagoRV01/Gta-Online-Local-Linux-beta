// ---------------------------------------------------------------- the game's own lobby menu (FE_MENU_VERSION_CORONA)
// GTA Online's job lobby is a pause-menu version of the game itself: fmmc_launcher opens it with ACTIVATE_FRONTEND_MENU
// and goes to a page with PAUSE_MENUCEPTION_GO_DEEPER; the script then fills its columns with scaleform methods.
// Pages: 100 settings, 101 lobby, 102 joined players, 103 invite players, 123 race.

// a movie call's argument (the end-of-job screens use it too, JobSession.inc)
struct CelArg { int t; int i; float f; std::string s; };   // t: 0 int, 1 float, 2 bool, 3 string
static CelArg CelI(int v) { return {0, v, 0.f, ""}; }
static CelArg CelF(float v) { return {1, 0, v, ""}; }
static CelArg CelB(bool v) { return {2, v ? 1 : 0, 0.f, ""}; }
static CelArg CelS(const std::string &v) { return {3, 0, 0.f, v}; }
static CelArg CelL(const std::string &label) { return {3, 0, 0.f, label}; }   // a game text label: its name, the movie looks it up (as Online passes them)
static CelArg CelText(const std::string &label, const std::string &sub = "", int n = -1) { return {sub.empty() ? (n >= 0 ? 6 : 4) : 5, n, 0.f, label + (sub.empty() ? "" : "\n" + sub)}; }   // a text command: a label, with its ~a~ or its number
static CelArg CelRaw(const std::string &t) { return {5, 0, 0.f, "STRING\n" + t}; }

// ---- calls: CelArg carries an int, a float, a bool, a text, a label
enum { FEP_SETTINGS = 100, FEP_LOBBY = 101, FEP_INVITE = 103, FEP_RACE = 123 };
static void FeArg(const CelArg &a) {
    if (a.t == 0) N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, a.i);
    else if (a.t == 1) N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_FLOAT, a.f);
    else if (a.t == 2) N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_BOOL, a.i);
    else N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_TEXTURE_NAME_STRING, a.s.c_str());   // literal, no 99-character limit
}
static void Fe(const char *method, const std::vector<CelArg> &args) {
    if (!NB(N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD_ON_FRONTEND, method))) return;
    for (const CelArg &a : args) FeArg(a);
    N(N_END_SCALEFORM_MOVIE_METHOD);
}
static void FeHead(const char *method, const std::vector<CelArg> &args) {
    if (!NB(N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD_ON_FRONTEND_HEADER, method))) return;
    for (const CelArg &a : args) FeArg(a);
    N(N_END_SCALEFORM_MOVIE_METHOD);
}
// the game's own text for a label, or ours when it is not loaded
static std::string FeText(const char *label, const char *ours) { if (!*label) return ours; std::string t = Label(label); return t.empty() ? ours : t; }
static std::string FePlain(const std::string &s) {   // without ~colour~ tokens: literal texts show them
    std::string o; bool in = false;
    for (char c : s) { if (c == '~') in = !in; else if (!in) o += c; }
    return o;
}
static std::string FeUpper(std::string s) { for (char &c : s) c = (char)toupper((unsigned char)c); return s; }

// ---- what a page shows. FeShow() compares it with what is on screen and sends only what changed.
struct FeRow {
    int type = 1;                       // 0 "< value >", 1 plain, 2 coloured (Confirm Settings, Play)
    std::string label, value;
    bool off = false;                   // greyed out: it can't be used now
    bool operator==(const FeRow &o) const { return type == o.type && label == o.label && value == o.value && off == o.off; }
};
struct FePlayer {
    std::string name, status; int rank = 0, colour = 116;   // colour: the status pill's (116 freemode blue, 18 green, 6 red, 12 yellow)
    bool operator==(const FePlayer &o) const { return name == o.name && status == o.status && rank == o.rank && colour == o.colour; }
};
struct FeDetail {
    std::string left, right; int icon = -1;   // icon: the job type's
    bool operator==(const FeDetail &o) const { return left == o.left && right == o.right && icon == o.icon; }
};
struct FeView {
    int page = 0;
    std::string title, desc, tab[3], help;
    int hue = 116;                      // the tabs' HUD colour
    std::vector<FeRow> rows; int sel = 0;
    std::vector<FePlayer> players; int slots = 0;   // slots: rows shown, empty ones included
    std::vector<FeDetail> details; std::string card, txd, tex; bool verified = true;
    std::string who; int whoRank = 0; std::array<float, 7> skills{};   // the character's card
    int ped = 0;                        // whose picture (a ped to clone)
    std::string carClass, carState;     // the race page: card is the vehicle's name
};
static struct {
    bool on = false, filled = false, back = false;
    int page = 0, asked = 0, readyAt = 0, sel = 0, selAt = 0;
    FeView shown;
    int ped = 0, pedFor = 0, pedAt = 0, freeAt = 0;
} g_fe;
static const int FE_MENU = 1112;        // the first column's menu id (vanilla's 112 + 1000)
static const char *FE_SKILLS[7] = {"Stamina", "Shooting", "Strength", "Stealth", "Flying", "Driving", "Lung Capacity"};
static const char *FE_SKILL_LABELS[7] = {"FACE_STAM", "FACE_SHOOT", "FACE_STR", "FACE_STEALTH", "FACE_FLY", "FACE_DRIV", "FACE_LUNG"};
static int FeMyPlayersCol(int page) { return page == FEP_SETTINGS ? 3 : page == FEP_LOBBY || page == FEP_RACE ? 1 : 0; }

// The menu's character wakes up and is lit through two natives (SET_PAUSE_MENU_PED_SLEEP_STATE / _LIGHTING) that do nothing
// unless GTA Online's network is open, so in story mode it always stood asleep in the dark. They only set two bytes of the
// menu's character (+3 asleep, +2 lit): we set those. Found by the first native's own code, so no address is fixed; when a
// game version has it otherwise, nothing is written.
static uint8_t *FeMenuPed() {
    static uint8_t **global = nullptr; static uint32_t off = 0; static bool looked = false;
    if (!looked) {
        looked = true;
        static const int P[] = {0x48,0x8B,0x05,-1,-1,-1,-1,0x48,0x85,0xC0,0x74,-1,0x48,0x8D,0x88,-1,-1,-1,-1,0xEB,-1,0x33,0xC9,0x48,0x85,0xC9,0x74,-1,0x48,0x85,0xC0,0x74,-1,
                                0x48,0x8D,0x88,-1,-1,-1,-1,0xEB,-1,0x33,0xC9,0x84,0xDB,0x0F,0x94,0xC0,0x88,0x41,0x03};
        const int n = (int)(sizeof(P) / sizeof(P[0]));
        uint8_t *base = (uint8_t *)GetModuleHandleA(nullptr);
        auto *nt = (IMAGE_NT_HEADERS64 *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
        auto *sec = IMAGE_FIRST_SECTION(nt);
        for (int k = 0; k < nt->FileHeader.NumberOfSections && !global; ++k) {
            if (!(sec[k].Characteristics & IMAGE_SCN_MEM_EXECUTE) || sec[k].Misc.VirtualSize < (DWORD)n) continue;
            uint8_t *a = base + sec[k].VirtualAddress, *e = a + sec[k].Misc.VirtualSize - n;
            for (; a < e && !global; ++a) {
                if (!(a = (uint8_t *)memchr(a, 0x48, e - a))) break;
                int i = 1; while (i < n && (P[i] < 0 || a[i] == P[i])) ++i;
                if (i == n) { int32_t rel; memcpy(&rel, a + 3, 4); memcpy(&off, a + 15, 4); global = (uint8_t **)(a + 7 + rel); }
            }
        }
        Log("menu character: %s", global ? "found" : "not found (it stays asleep)");
        if (off > 0x40000) global = nullptr;
    }
    return global && *global ? *global + off : nullptr;
}
static void FePedAwake(bool lit, bool awake) { if (uint8_t *m = FeMenuPed()) { m[2] = lit ? 1 : 0; m[3] = awake ? 0 : 1; } }

static void FePedGone() {   // the one we gave: the menu draws its own copy, ours would stay in the world where you stand
    if (g_fe.ped && Exists(g_fe.ped)) { int p = g_fe.ped; N(N_SET_ENTITY_AS_MISSION_ENTITY, p, 1, 1); N(N_DELETE_ENTITY, &p); }
    g_fe.ped = 0;
}
static void FeClose() {
    if (!g_fe.on) return;
    if (NB(N<int>(N_IS_PAUSE_MENU_ACTIVE))) N(N_SET_FRONTEND_ACTIVE, 0);
    g_fe.on = g_fe.filled = false; g_fe.page = 0; g_fe.shown = FeView(); g_fe.pedFor = 0;
    FePedAwake(false, false);
    FePedGone();
}
static uint32_t FeVersion(int page) {
    return Joaat(page == FEP_SETTINGS ? "FE_MENU_VERSION_CORONA" : page == FEP_LOBBY ? "FE_MENU_VERSION_CORONA_LOBBY" : page == FEP_RACE ? "FE_MENU_VERSION_CORONA_RACE" : "FE_MENU_VERSION_CORONA_INVITE_PLAYERS");
}
static void FeSendRows(const FeView &v, bool all) {
    if (v.page == FEP_INVITE) return;
    for (int i = 0; i < (int)v.rows.size(); ++i) {
        const FeRow &r = v.rows[i];
        if (!all && r == g_fe.shown.rows[i]) continue;
        const char *m = all ? "SET_DATA_SLOT" : "UPDATE_SLOT";
        if (r.type == 0) Fe(m, {CelI(0), CelI(i), CelI(FE_MENU), CelI(i), CelI(r.off ? 1 : 0), CelI(0), CelI(1), CelS(r.label), CelI(0), CelI(0), CelS(r.value), CelI(0), CelB(r.off), CelI(0), CelB(false), CelI(0)});
        else Fe(m, {CelI(0), CelI(i), CelI(FE_MENU), CelI(i), CelI(r.type), CelI(0), CelI(1), CelS(r.label), CelI(0), CelI(0), CelS(r.value), CelI(116)});
    }
}
static void FeSendPlayers(const FeView &v) {
    int col = FeMyPlayersCol(v.page);
    Fe("SET_DATA_SLOT_EMPTY", {CelI(col)});
    int n = std::max(v.slots, (int)v.players.size());
    for (int i = 0; i < n && i < 16; ++i) {
        int menu = col == 0 ? FE_MENU : FE_MENU + 1;
        if (v.page == FEP_RACE) {   // the racers' list (mpMMCard): green once ready
            if (i >= (int)v.players.size()) break;
            const FePlayer &p = v.players[i];
            Fe("SET_DATA_SLOT", {CelI(col), CelI(i), CelI(menu), CelI(i), CelI(2), CelI(p.rank), CelI(1), CelS(p.name), CelI(p.colour), CelI(0), CelI(0), CelI(65), CelI(-1), CelS(""), CelS("")});
            continue;
        }
        if (i < (int)v.players.size()) {
            const FePlayer &p = v.players[i];
            if (p.status.empty()) Fe("SET_DATA_SLOT", {CelI(col), CelI(i), CelI(menu), CelI(i), CelI(2), CelI(p.rank), CelI(1), CelS(p.name), CelI(116), CelB(false), CelI(0), CelI(65), CelI(0), CelS(""), CelI(0)});
            else Fe("SET_DATA_SLOT", {CelI(col), CelI(i), CelI(menu), CelI(i), CelI(2), CelI(p.rank), CelI(1), CelS(p.name), CelI(116), CelB(false), CelI(0), CelI(65), CelI(0), CelS(""), CelI(0), CelS(p.status), CelI(p.colour)});
        } else Fe("SET_DATA_SLOT", {CelI(col), CelI(i), CelI(menu), CelI(-1), CelI(0), CelS(""), CelI(1), CelS(""), CelI(-1), CelI(0), CelI(0), CelI(0)});
    }
    Fe("DISPLAY_DATA_SLOT", {CelI(col)});
}
static void FeSendCard(const FeView &v) {
    if (v.page == FEP_LOBBY) {
        std::vector<CelArg> t = {CelI(2), CelS(FeUpper(v.who)), CelI(116), CelB(true)}, d = {CelI(2), CelI(0)};
        for (int i = 0; i < 7; ++i) { t.push_back(CelS(FeText(FE_SKILL_LABELS[i], FE_SKILLS[i]))); d.push_back(CelF(v.skills[i])); }
        for (int i = 0; i < 7; ++i) t.push_back(CelB(true));
        Fe("SET_COLUMN_TITLE", t);
        Fe("SET_DESCRIPTION", d);
    } else if (v.page == FEP_RACE) {
        Fe("SET_COLUMN_TITLE", {CelI(3), CelS(v.card), CelS(v.carClass), CelI(0)});
        Fe("SET_DESCRIPTION", {CelI(3), CelS(v.carState), CelI(18)});
    } else if (v.page == FEP_INVITE) {
        Fe("SET_DATA_SLOT_EMPTY", {CelI(2)});
        Fe("SET_COLUMN_TITLE", {CelI(2), CelS(v.who), CelS(""), CelI(116), CelI(65), CelI(v.whoRank), CelS(v.who), CelS(""), CelS("")});
        for (int i = 0; i < 7; ++i)
            Fe("SET_DATA_SLOT", {CelI(2), CelI(i + 1), CelI(FE_MENU + 1), CelI(0), CelI(0), CelI(0), CelI(1), CelS(FeText(FE_SKILL_LABELS[i], FE_SKILLS[i])), CelS(""), CelI((int)(v.skills[i] * 100))});
        Fe("DISPLAY_DATA_SLOT", {CelI(2)});
    }
}
static void FeSendDetails(const FeView &v) {
    if (v.page != FEP_SETTINGS) return;
    Fe("SET_DATA_SLOT_EMPTY", {CelI(1)});
    Fe("SET_COLUMN_TITLE", {CelI(1), CelS(""), CelS(v.card), CelI(v.verified ? 1 : 0), CelS(v.txd), CelS(v.tex), CelI(v.tex.empty() ? 0 : 1), CelI(0)});
    for (int i = 0; i < (int)v.details.size(); ++i) {
        const FeDetail &d = v.details[i];
        if (d.icon >= 0) Fe("SET_DATA_SLOT", {CelI(1), CelI(i), CelI(FE_MENU + 1), CelI(i), CelI(2), CelI(0), CelI(1), CelS(d.left), CelS(d.right), CelI(d.icon), CelI(0), CelB(false)});
        else Fe("SET_DATA_SLOT", {CelI(1), CelI(i), CelI(FE_MENU + 1), CelI(i), CelI(0), CelI(0), CelI(1), CelS(d.left), CelS(d.right)});
    }
    Fe("DISPLAY_DATA_SLOT", {CelI(1)});
}
static void FeHighlight(int i) {
    g_fe.sel = i; g_fe.selAt = Now();
    Fe("SET_COLUMN_HIGHLIGHT", {CelI(0), CelI(i), CelB(false), CelB(true)});
}
static void FeFill(const FeView &v) {   // a page that has just opened
    N(N_PAUSE_MENU_SET_BUSY_SPINNER, 0, 0, 0);
    N(N_TAKE_CONTROL_OF_FRONTEND);
    for (int c = 0; c < 4; ++c) Fe("SET_DATA_SLOT_EMPTY", {CelI(c)});
    if (v.page == FEP_RACE) for (int c = 0; c < 9; ++c) Fe("SHOW_COLUMN", {CelI(c), CelB(c == 0 || c == 1 || c == 3)});
    FeHead("SHIFT_CORONA_DESC", {CelB(true), CelB(false)});
    FeHead("SET_HEADER_TITLE", {CelS(v.title), CelB(false), CelS(v.desc), CelB(false)});
    FeHead("SHOW_HEADING_DETAILS", {CelB(false)});
    FeHead("SET_ALL_HIGHLIGHTS", {CelB(true), CelI(v.hue)});
    for (int i = 0; i < 3; ++i) FeHead("SET_MENU_HEADER_TEXT_BY_INDEX", {CelI(i), CelS(v.tab[i]), CelI(0), CelB(true)});
    if (v.page == FEP_SETTINGS) { Fe("SHOW_COLUMN", {CelI(2), CelB(false)}); Fe("SHOW_COLUMN", {CelI(1), CelB(true)}); Fe("SHOW_COLUMN", {CelI(3), CelB(true)}); }
    FeSendRows(v, true);
    if (v.page != FEP_INVITE) Fe("DISPLAY_DATA_SLOT", {CelI(0)});
    FeSendPlayers(v);
    FeSendDetails(v);
    FeSendCard(v);
    Fe("SET_COLUMN_FOCUS", {CelI(0), CelB(true), CelB(true), CelB(true)});
    Fe("SET_COLUMN_CAN_JUMP", {CelI(0), CelB(false)});
    FeHighlight(v.sel);
    Fe("SET_DESCRIPTION", {CelI(0), CelS(v.help), CelB(false)});
    N(N_PAUSE_MENU_ACTIVATE_CONTEXT, Joaat("DISPLAY_CORONA_BUTTONS"));
    N(N_PAUSE_MENU_REDRAW_INSTRUCTIONAL_BUTTONS, 0);
    N(N_RELEASE_CONTROL_OF_FRONTEND);
    g_fe.shown = v; g_fe.filled = true; g_fe.pedFor = 0; if (g_fe.ped) FePedGone(); g_fe.freeAt = 0;
}
// the INVITE page's list is the game's own (it looks for the players of a Rockstar session and says "No Players"): that
// message goes, and the columns show our session's players
static void FeOwnPlayers(const FeView &v) {
    Fe("SHOW_WARNING_MESSAGE", {CelB(false)});
    for (int c = 0; c < 3; ++c) Fe("SHOW_COLUMN", {CelI(c), CelB(true)});
    FeSendPlayers(v);
    FeSendCard(v);
    Fe("SET_COLUMN_FOCUS", {CelI(0), CelB(true), CelB(true), CelB(true)});
    FeHighlight(g_fe.sel);
}
static void FePedTick(const FeView &v) {   // the character standing in the card
    if (v.page == FEP_SETTINGS || v.page == FEP_RACE || !v.ped || !Exists(v.ped)) return;
    FePedAwake(true, true);
    N(N_SET_SCRIPT_GFX_DRAW_BEHIND_PAUSEMENU, 1);   // the card's dark back: the ped's own view only covers half of the column in story mode
    N(N_DRAW_RECT, 931.f / 1280.f, 375.f / 720.f, 288.f / 1280.f, 430.f / 720.f, 0, 0, 0, 255, 0);
    N(N_SET_SCRIPT_GFX_DRAW_BEHIND_PAUSEMENU, 0);
    if (g_fe.pedFor == v.ped || Now() - g_fe.pedAt < 400) return;
    FePedGone();
    g_fe.pedAt = Now(); g_fe.pedFor = v.ped;
    int ped = N<int>(N_CLONE_PED, v.ped, 0, 0, 1);
    if (!ped) return;
    g_fe.ped = ped;
    N(N_SET_ENTITY_VISIBLE, ped, 1, 0);
    N(N_SET_ENTITY_COLLISION, ped, 0, 0);
    N(N_GIVE_PED_TO_PAUSE_MENU, ped, v.page == FEP_LOBBY ? 2 : 1);   // the menu owns it from here
}
// each frame of a page: opens it, fills it, keeps it up to date. True once it can be used.
static bool FeShow(const FeView &v) {
    int now = Now();
    if (!g_fe.on || g_fe.page != v.page) {
        bool up = NB(N<int>(N_IS_PAUSE_MENU_ACTIVE));
        if (up) N(N_RESTART_FRONTEND_MENU, FeVersion(v.page), -1); else N(N_ACTIVATE_FRONTEND_MENU, FeVersion(v.page), 0, -1);
        N(N_DISABLE_PAUSEMENU_SPINNER, 1);
        if (!NB(N<int>(N_HAS_THIS_ADDITIONAL_TEXT_LOADED, "FMMC", 2))) N(N_REQUEST_ADDITIONAL_TEXT, "FMMC", 2);
        g_fe.on = true; g_fe.filled = false; g_fe.page = v.page; g_fe.asked = now; g_fe.readyAt = 0;
        return false;
    }
    if (!NB(N<int>(N_IS_PAUSE_MENU_ACTIVE))) {
        if (now - g_fe.asked > 1500) { g_fe.on = false; }   // it was shut (another menu, the game): again
        return false;
    }
    if (!g_fe.filled) {
        if (NB(N<int>(N_IS_PAUSE_MENU_RESTARTING)) || !NB(N<int>(N_IS_FRONTEND_READY_FOR_CONTROL))) return false;
        bool layout = NB(N<int>(N_HAS_MENU_LAYOUT_CHANGED_EVENT_OCCURRED));
        if (!layout && now - g_fe.asked < 1200) return false;
        FeFill(v);
        return false;
    }
    FeView &s = g_fe.shown;
    if (v.title != s.title || v.desc != s.desc) FeHead("SET_HEADER_TITLE", {CelS(v.title), CelB(false), CelS(v.desc), CelB(false)});
    for (int i = 0; i < 3; ++i) if (v.tab[i] != s.tab[i]) FeHead("SET_MENU_HEADER_TEXT_BY_INDEX", {CelI(i), CelS(v.tab[i]), CelI(0), CelB(true)});
    if (v.rows.size() != s.rows.size()) {
        Fe("SET_DATA_SLOT_EMPTY", {CelI(0)});
        FeSendRows(v, true);
        if (v.page != FEP_INVITE) { Fe("DISPLAY_DATA_SLOT", {CelI(0)}); FeHighlight(std::min(v.sel, (int)v.rows.size() - 1)); s.help.clear(); }
    } else if (!(v.rows == s.rows)) FeSendRows(v, false);
    if (!(v.players == s.players) || v.slots != s.slots) { FeSendPlayers(v); if (v.page == FEP_INVITE) FeHighlight(v.sel); }
    if (!(v.details == s.details) || v.card != s.card || v.tex != s.tex) FeSendDetails(v);
    if (v.who != s.who || v.whoRank != s.whoRank || v.skills != s.skills || (v.page == FEP_RACE && (v.card != s.card || v.carState != s.carState))) FeSendCard(v);
    if (v.sel != g_fe.sel) FeHighlight(v.sel);
    if (v.help != s.help) Fe("SET_DESCRIPTION", {CelI(0), CelS(v.help), CelB(false)});
    if (v.page == FEP_INVITE && now > g_fe.freeAt) { g_fe.freeAt = now + 1000; if (now - g_fe.asked < 6000) FeOwnPlayers(v); else Fe("SHOW_WARNING_MESSAGE", {CelB(false)}); }
    int keep = g_fe.sel;
    s = v; s.sel = keep;
    FePedTick(v);
    // which row is lit: the menu moves by itself (keys, pad, mouse) and says so
    if (NB(N<int>(N_HAS_MENU_LAYOUT_CHANGED_EVENT_OCCURRED))) {
        uint64_t last = 0, menu = 0, item = 0;
        N(N_GET_MENU_LAYOUT_CHANGED_EVENT_DETAILS, &last, &menu, &item);
        int i = (int)item, n = v.page == FEP_INVITE ? (int)v.players.size() : (int)v.rows.size();
        if (now - g_fe.selAt > 120 && i >= 0 && i < n) g_fe.sel = i;
    }
    return now - g_fe.asked > 350;
}
struct FeInput { bool select = false, back = false; int side = 0, move = 0; };
static FeInput FeRead() {
    FeInput in;
    static int next = 0, held = 0, nextMove = 0, heldMove = 0;
    auto down = [](int c) { return PadHeld(c) || NB(N<int>(N_IS_DISABLED_CONTROL_PRESSED, 2, c)); };
    auto rel = [](int c) { return NB(N<int>(N_IS_CONTROL_JUST_RELEASED, 2, c)) || NB(N<int>(N_IS_DISABLED_CONTROL_JUST_RELEASED, 2, c)); };
    int now = Now();
    int side = down(190) ? 1 : down(189) ? -1 : 0;
    if (side && (side != held || now >= next)) { in.side = side; next = now + (side == held ? 130 : 350); }
    held = side;
    int move = down(187) ? 1 : down(188) ? -1 : 0;   // the script moves the lit row itself, as fmmc_launcher does
    if (move && (move != heldMove || now >= nextMove)) { in.move = move; nextMove = now + (move == heldMove ? 130 : 350); }
    heldMove = move;
    in.select = rel(201);
    in.back = rel(202);
    // the mouse: a click on the lit row; on a "< value >" row its left half goes back
    if (!in.select && rel(237) && N<int>(N_PAUSE_MENU_GET_MOUSE_HOVER_UNIQUE_ID) == g_fe.sel && now - g_fe.selAt > 150) {
        const FeView &v = g_fe.shown;
        if (v.page != FEP_INVITE && g_fe.sel < (int)v.rows.size() && v.rows[g_fe.sel].type == 0) in.side = N<float>(N_GET_CONTROL_NORMAL, 2, 239) < 0.34f ? -1 : 1;
        else in.select = true;
    }
    return in;
}

// test commands: feopen <MENU> [page] | fedeep <page> | fe <METHOD> [args] | feh <METHOD> [args] (header) | fectl 1|0
// | fectx <+|->NAME | festat | feclose
struct FeDebug { bool on = false; } g_fed;
static void FeStat(const char *why) {
    Log("fe %s: active %d state %d restarting %d ready %d version %08X wants %d", why, N<int>(N_IS_PAUSE_MENU_ACTIVE), N<int>(N_GET_PAUSE_MENU_STATE),
        N<int>(N_IS_PAUSE_MENU_RESTARTING), N<int>(N_IS_FRONTEND_READY_FOR_CONTROL), N<uint32_t>(N_GET_CURRENT_FRONTEND_MENU_VERSION), N<int>(N_CODE_WANTS_SCRIPT_TO_TAKE_CONTROL));
}
static void FeDebugTick() {
    if (!g_fed.on) return;
    if (NB(N<int>(N_HAS_MENU_LAYOUT_CHANGED_EVENT_OCCURRED))) {
        uint64_t a = 0, b = 0, c = 0;
        N(N_GET_MENU_LAYOUT_CHANGED_EVENT_DETAILS, &a, &b, &c);
        Log("fe layout: last %d menu %d item %d", (int)a, (int)b, (int)c);
    }
    if (NB(N<int>(N_HAS_MENU_TRIGGER_EVENT_OCCURRED))) {
        uint64_t a = 0, b = 0;
        N(N_GET_MENU_TRIGGER_EVENT_DETAILS, &a, &b);
        Log("fe trigger: last %d item %d", (int)a, (int)b);
    }
}
static bool FeDebugCommand(const std::vector<std::string> &a) {
    if (a[0] == "feopen" && a.size() > 1) {
        g_fed.on = true;
        N(N_ACTIVATE_FRONTEND_MENU, Joaat(a[1].c_str()), 0, -1);
        int t0 = Now(), frames = 0;
        while (Now() - t0 < 4000 && !(NB(N<int>(N_IS_PAUSE_MENU_ACTIVE)) && NB(N<int>(N_IS_FRONTEND_READY_FOR_CONTROL)))) { Wait(0); ++frames; FeDebugTick(); }
        Log("feopen %s: %d ms, %d frames", a[1].c_str(), Now() - t0, frames);
        if (a.size() > 2) N(N_PAUSE_MENUCEPTION_GO_DEEPER, std::atoi(a[2].c_str()));
        FeStat("open");
        return true;
    }
    if (a[0] == "fedeep" && a.size() > 1) { N(N_PAUSE_MENUCEPTION_GO_DEEPER, std::atoi(a[1].c_str())); return true; }
    if (a[0] == "fekick") { N(N_PAUSE_MENUCEPTION_THE_KICK); return true; }
    if ((a[0] == "fe" || a[0] == "feh") && a.size() > 1) {
        bool ok = NB(N<int>(a[0] == "fe" ? N_BEGIN_SCALEFORM_MOVIE_METHOD_ON_FRONTEND : N_BEGIN_SCALEFORM_MOVIE_METHOD_ON_FRONTEND_HEADER, a[1].c_str()));
        if (ok) { for (size_t i = 2; i < a.size(); ++i) SfArg(a[i]); N(N_END_SCALEFORM_MOVIE_METHOD); }
        else Log("fe %s: refused", a[1].c_str());
        return true;
    }
    if (a[0] == "fectl" && a.size() > 1) { if (a[1] == "1") N(N_TAKE_CONTROL_OF_FRONTEND); else N(N_RELEASE_CONTROL_OF_FRONTEND); return true; }
    if (a[0] == "fectx" && a.size() > 1) {
        uint32_t h = Joaat(a[1].c_str() + 1);
        if (a[1][0] == '+') N(N_PAUSE_MENU_ACTIVATE_CONTEXT, h); else N(N_PAUSE_MENU_DEACTIVATE_CONTEXT, h);
        N(N_PAUSE_MENU_REDRAW_INSTRUCTIONAL_BUTTONS, 0);
        return true;
    }
    if (a[0] == "fespin" && a.size() > 1) { N(N_PAUSE_MENU_SET_BUSY_SPINNER, std::atoi(a[1].c_str()), 0, 0); N(N_DISABLE_PAUSEMENU_SPINNER, 1); return true; }
    if (a[0] == "feped") { int p = N<int>(N_CLONE_PED, Me(), 0, 0, 1); N(N_GIVE_PED_TO_PAUSE_MENU, p, a.size() > 1 ? std::atoi(a[1].c_str()) : 2); N(N_SET_PAUSE_MENU_PED_LIGHTING, 1); N(N_SET_PAUSE_MENU_PED_SLEEP_STATE, 1); return true; }
    if (a[0] == "fepl" && a.size() > 2) { FePedAwake(std::atoi(a[1].c_str()) != 0, std::atoi(a[2].c_str()) != 0); return true; }   // fepl <light> <awake>
    if (a[0] == "feps") {   // feps: what the menu's character is doing (test)
        static const char *A[][2] = {{"mp_sleep", "sleep_loop"}, {"mp_sleep", "sleep_intro"}, {"mp_sleep", "sleep_outro"}, {"mp_sleep", "bind_pose_180"}, {"mp_sleep", "bind_pose"}};
        std::string s;
        for (auto &x : A) if (NB(N<int>(N_IS_ENTITY_PLAYING_ANIM, g_fe.ped, x[0], x[1], 3))) s += std::string(" ") + x[1];
        Vec3 p = Pos(g_fe.ped);
        Log("menu ped %d exists %d at %.1f %.1f %.1f visible %d dict %d playing:%s", g_fe.ped, (int)Exists(g_fe.ped), p.x, p.y, p.z, NB(N<int>(N_IS_ENTITY_VISIBLE, g_fe.ped)) ? 1 : 0, NB(N<int>(N_DOES_ANIM_DICT_EXIST, "mp_sleep")) ? 1 : 0, s.c_str());
        return true;
    }
    if (a[0] == "fean" && a.size() > 2) {   // fean <dict> <clip>: that animation on it (test)
        N(N_REQUEST_ANIM_DICT, a[1].c_str());
        for (int i = 0; i < 40 && !NB(N<int>(N_HAS_ANIM_DICT_LOADED, a[1].c_str())); ++i) Wait(50);
        N(N_TASK_PLAY_ANIM, g_fe.ped, a[1].c_str(), a[2].c_str(), 8.f, -8.f, -1, 1, 0.f, 0, 0, 0);
        return true;
    }
    if (a[0] == "feclr") { N(N_CLEAR_PED_TASKS_IMMEDIATELY, g_fe.ped); return true; }
    if (a[0] == "fetc") { if (a.size() > 1) N(N_SET_TIMECYCLE_MODIFIER, a[1].c_str()); else N(N_CLEAR_TIMECYCLE_MODIFIER); return true; }   // fetc [name]: the lobby's picture effect
    if (a[0] == "festat") { FeStat("stat"); return true; }
    if (a[0] == "feclose") { N(N_SET_FRONTEND_ACTIVE, 0); g_fed.on = false; return true; }
    return false;
}
