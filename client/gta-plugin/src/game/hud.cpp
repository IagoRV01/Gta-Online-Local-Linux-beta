#include "game/hud.h"
#include <windows.h>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include "engine/gta.h"
#include "engine/shv.h"
#include "common/log.h"
#include "game/remote.h"

namespace hud {

namespace {

constexpr int kShowMs = 6000;
constexpr int kMultiplayerInfo = 20;   // INPUT_MULTIPLAYER_INFO (Z / d-pad down)
int g_showUntil = 0;

// ---- the money: GTA Online's own BANK / CASH display. The game's HUD code for it runs outside network games too, but its
// balances only come from the network shop: the function that reads them answers with yours while you are YOU (it did
// nothing in story mode, and still does nothing for the story characters). The changes (+$500) are the game's as well.
std::atomic<int64_t> g_wallet{-1}, g_bank{-1};
std::atomic<uint64_t> g_fedAt{0};
void Balances(int64_t *wallet, int64_t *bank) {
    if (GetTickCount64() - g_fedAt.load() > 1000) return;
    *wallet = g_wallet.load(); *bank = g_bank.load();
}
uint8_t *Find(const char *pat) {
    std::vector<int> p;
    for (const char *c = pat; *c;) { if (*c == ' ') { ++c; continue; } if (*c == '?') { p.push_back(-1); ++c; continue; } p.push_back((int)strtol(std::string(c, 2).c_str(), nullptr, 16)); c += 2; }
    auto *base = (uint8_t *)GetModuleHandleA(nullptr);
    auto *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    auto *sec = IMAGE_FIRST_SECTION(nt);
    uint8_t *found = nullptr;
    for (int s = 0; s < nt->FileHeader.NumberOfSections; ++s) {
        if (!(sec[s].Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        uint8_t *a = base + sec[s].VirtualAddress, *e = a + sec[s].Misc.VirtualSize - p.size();
        for (; a < e; ++a) {
            if (*a != p[0]) continue;
            size_t k = 1;
            while (k < p.size() && (p[k] < 0 || a[k] == p[k])) ++k;
            if (k == p.size()) { if (found) return nullptr; found = a; }
        }
    }
    return found;
}
void Poke(uint8_t *at, const void *b, size_t n) {
    DWORD old = 0;
    if (!VirtualProtect(at, n, PAGE_EXECUTE_READWRITE, &old)) return;
    memcpy(at, b, n);
    VirtualProtect(at, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, n);
}
uint8_t *g_storyCash = nullptr;   // the jump that skips the story characters' cash line in a network game
bool g_native = false, g_storyOff = false;
void Install() {
    static bool done = false;
    if (done) return;
    done = true;
    uint8_t *f = Find("48 89 5C 24 08 57 48 83 EC 20 80 3D ? ? ? ? 00 48 8B DA 48 8B F9 74 51");
    g_storyCash = Find("48 83 EC 20 33 DB 38 1D ? ? ? ? 0F 85 ? ? 00 00 8B FB 44 8B F3 E8");
    if (!f || !g_storyCash) { LOGW("hud", "-", "%s", "the game's cash display was not found: ours is drawn"); g_storyCash = nullptr; return; }
    g_storyCash += 12;
    uint8_t j[14] = {0xFF, 0x25, 0, 0, 0, 0};
    uint64_t to = (uint64_t)&Balances;
    memcpy(j + 6, &to, 8);
    Poke(f, j, sizeof j);
    g_native = true;
    LOGI("hud", "-", "%s", "GTA Online's cash display connected");
}
void StoryCash(bool off) {
    if (!g_storyCash || off == g_storyOff) return;
    static uint8_t orig[6];
    if (off) { memcpy(orig, g_storyCash, 6); uint8_t n[6] = {0x90, 0xE9, orig[2], orig[3], orig[4], orig[5]}; Poke(g_storyCash, n, 6); }
    else Poke(g_storyCash, orig, 6);
    g_storyOff = off;
}
bool g_shown = false;
void Display(bool on) {
    if (on == g_shown) return;
    g_shown = on;
    if (on) { N(N_SET_MULTIPLAYER_WALLET_CASH); N(N_SET_MULTIPLAYER_BANK_CASH); }
    else { N(N_REMOVE_MULTIPLAYER_WALLET_CASH); N(N_REMOVE_MULTIPLAYER_BANK_CASH); }
}

// ---- the player list and the big radar on Z / d-pad down, as freemode.ysc does them (func_15479, func_23558): a tap opens
// the list, another one the big radar, a third closes it; both go away by themselves after 10 seconds. The list is Online's
// own movie (mp_mm_card_freemode): SET_DATA_SLOT(slot, rank, name, HUD colour, 65 = the rank badge, position or -1, job
// points, crew tag, job points kind, headshot, headshot, "F" friend / "C" crew), SET_TITLE, SET_HIGHLIGHT, DISPLAY_VIEW.
int g_card = 0, g_info = 0, g_infoAt = 0, g_page = 0;   // g_info: 0 nothing, 1 the list, 2 the big radar
std::string g_cardSig;
struct Shot { int handle = 0, next = 0, temp = 0, at = 0; };   // the picture shown, the one being made, the copy of a far player it is made from
std::map<int, Shot> g_shots;   // by player

std::string ShotTxd(int h) {
    if (!h || !NB(N<int>(N_IS_PEDHEADSHOT_VALID, h)) || !NB(N<int>(N_IS_PEDHEADSHOT_READY, h))) return "";
    const char *t = N<const char *>(N_GET_PEDHEADSHOT_TXD_STRING, h);
    return t ? t : "";
}
void DropTemp(Shot &s) { if (s.temp) { if (N<int>(N_DOES_ENTITY_EXIST, s.temp)) N(N_DELETE_PED, &s.temp); s.temp = 0; } }
// one picture at a time is made, so that a full session does not cost a hitch
std::string Headshot(const PlayerRow &p, bool &busy) {
    Shot &s = g_shots[p.key];
    int now = gta::GameTimeMs();
    if (s.next) {
        if (!ShotTxd(s.next).empty()) { if (s.handle) N(N_UNREGISTER_PEDHEADSHOT, s.handle); s.handle = s.next; s.next = 0; s.at = now; DropTemp(s); }
        else if (now - s.at > 8000 || now < s.at) { N(N_UNREGISTER_PEDHEADSHOT, s.next); s.next = 0; s.at = now; DropTemp(s); }
        else busy = true;
    } else if (!busy && (!s.handle || now - s.at > 60000 || now < s.at)) {   // clothes change: a new one a minute
        int ped = p.ped && N<int>(N_DOES_ENTITY_EXIST, p.ped) ? p.ped : 0;
        if (!ped) {
            if (!s.temp) { gta::Vec3 me = gta::Pos(gta::PlayerPed()); s.temp = remote::LookPed((uint16_t)p.key, me.x, me.y, me.z - 25.f); if (s.temp) { s.at = now; busy = true; return ShotTxd(s.handle); } }
            ped = s.temp;
        }
        if (ped) { s.next = N<int>(N_REGISTER_PEDHEADSHOT, ped, 0, 0); s.at = now; busy = true; }
    }
    return ShotTxd(s.handle);
}

void ScStr(const std::string &s) { N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_PLAYER_NAME_STRING, s.c_str()); }
void ScInt(int v) { N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, v); }

void CloseCard() {
    if (g_card) { N(N_SET_SCALEFORM_MOVIE_AS_NO_LONGER_NEEDED, &g_card); g_card = 0; N(N_THEFEED_SET_SCRIPTED_MENU_HEIGHT, 0.f); }
    g_cardSig.clear(); g_page = 0;
}
void PlayerCard(const std::vector<PlayerRow> &players) {
    if (!g_card) g_card = N<int>(N_REQUEST_SCALEFORM_MOVIE, "mp_mm_card_freemode");
    N(N_HIDE_HELP_TEXT_THIS_FRAME); N(N_HIDE_HUD_COMPONENT_THIS_FRAME, 10); N(N_HIDE_HUD_COMPONENT_THIS_FRAME, 11);   // help and the feed give way to it
    N(N_THEFEED_SET_SCRIPTED_MENU_HEIGHT, 1.f - (1.f - N<float>(N_GET_SAFE_ZONE_SIZE)) - 0.6347182f);
    if (!NB(N<int>(N_HAS_SCALEFORM_MOVIE_LOADED, g_card))) return;
    int n = (int)players.size(), first = g_page * 16, last = n < first + 16 ? n : first + 16, mine = 0;
    std::vector<std::string> shots;
    std::string sig = std::to_string(n) + "/" + std::to_string(g_page);
    bool busy = false;
    for (int i = first; i < last; ++i) {
        shots.push_back(Headshot(players[i], busy));
        if (players[i].self) mine = i - first;
        sig += "|" + players[i].name + ";" + std::to_string(players[i].rank) + ";" + std::to_string(players[i].org) + ";" + shots.back();
    }
    if (sig != g_cardSig) {   // sent again only when something in it changed
        g_cardSig = sig;
        N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, g_card, "SET_DATA_SLOT_EMPTY"); ScInt(0); ScInt(0); N(N_END_SCALEFORM_MOVIE_METHOD);
        N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, g_card, "SET_TITLE");
        N(N_BEGIN_TEXT_COMMAND_SCALEFORM_STRING, "HUD_LBD_FMI"); N(N_ADD_TEXT_COMPONENT_INTEGER, n); N(N_END_TEXT_COMMAND_SCALEFORM_STRING);   // GTA Online (Invite, n)
        if (n > 16) { N(N_BEGIN_TEXT_COMMAND_SCALEFORM_STRING, "LBD_DPD_CNT"); N(N_ADD_TEXT_COMPONENT_INTEGER, g_page + 1); N(N_ADD_TEXT_COMPONENT_INTEGER, 2); N(N_END_TEXT_COMMAND_SCALEFORM_STRING); }
        else ScStr("");
        N(N_END_SCALEFORM_MOVIE_METHOD);
        for (int i = first; i < last; ++i) {
            const PlayerRow &p = players[i];
            N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, g_card, "SET_DATA_SLOT");
            ScInt(i - first); ScInt(p.rank > 0 ? p.rank : 1); ScStr(p.name);
            ScInt(p.org ? p.org : 116); ScInt(65); ScInt(-1);   // its organisation's colour or HUD_COLOUR_FREEMODE, the rank badge, no position
            ScStr(""); ScStr(""); ScInt(0);
            const std::string &t = shots[i - first];
            if (t.empty()) { ScStr(""); ScStr(""); }
            else { N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_TEXTURE_NAME_STRING, t.c_str()); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_TEXTURE_NAME_STRING, t.c_str()); }
            ScStr("");
            N(N_END_SCALEFORM_MOVIE_METHOD);
        }
        if (g_page * 16 <= mine + first) { N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, g_card, "SET_HIGHLIGHT"); ScInt(mine); N(N_END_SCALEFORM_MOVIE_METHOD); }
        N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, g_card, "COLLAPSE"); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_BOOL, 0); N(N_END_SCALEFORM_MOVIE_METHOD);
        N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, g_card, "DISPLAY_VIEW"); N(N_END_SCALEFORM_MOVIE_METHOD);
    }
    N(N_SET_SCRIPT_GFX_ALIGN, 76, 84);   // to the safe zone's left and top
    N(N_SET_SCRIPT_GFX_DRAW_ORDER, 7);
    N(N_DRAW_SCALEFORM_MOVIE, g_card, 0.122f, 0.3f, 0.28f, 0.6f, 255, 255, 255, 255, 0);
    N(N_SET_SCRIPT_GFX_DRAW_ORDER, 4);
    N(N_RESET_SCRIPT_GFX_ALIGN);
}
void ForgetShots(const std::vector<PlayerRow> &players) {   // players who left
    for (auto it = g_shots.begin(); it != g_shots.end();) {
        bool here = false;
        for (const auto &p : players) here = here || p.key == it->first;
        if (here) { ++it; continue; }
        DropTemp(it->second);
        for (int h : {it->second.handle, it->second.next}) if (h) N(N_UNREGISTER_PEDHEADSHOT, h);
        it = g_shots.erase(it);
    }
}
void SetInfo(int s) {
    if (s == g_info) return;
    if ((s == 2) != (g_info == 2)) N(N_SET_BIGMAP_ACTIVE, s == 2 ? 1 : 0, 0);
    if (s != 1) CloseCard();
    g_info = s; g_infoAt = gta::GameTimeMs();
}

}  // namespace

std::string Money(int64_t v) {
    bool neg = v < 0;
    unsigned long long u = neg ? (unsigned long long)(-v) : (unsigned long long)v;
    std::string digits = std::to_string(u), out;
    int n = (int)digits.size();
    for (int i = 0; i < n; ++i) {
        out += digits[i];
        if ((n - i - 1) % 3 == 0 && i != n - 1) out += ',';
    }
    return (neg ? "-$" : "$") + out;
}

void OnMoneyChange(int64_t, int64_t) { ShowMoney(kShowMs); }   // the display itself shows the change

void ShowMoney(int ms) { int t = gta::GameTimeMs() + ms; if (t > g_showUntil) g_showUntil = t; }

int InfoState() { return g_info; }
void Reset() { SetInfo(0); ForgetShots({}); g_showUntil = 0; if (g_native) { Display(false); g_fedAt = 0; StoryCash(false); } }

void Frame(int64_t wallet, int64_t bank, const std::vector<PlayerRow> &players, const std::string &status) {
    Install();
    g_wallet = wallet; g_bank = bank; g_fedAt = GetTickCount64();
    StoryCash(true);
    if (!g_native) for (int c : {3, 4, 13}) N(N_HIDE_HUD_COMPONENT_THIS_FRAME, c);
    int now = gta::GameTimeMs();
    ForgetShots(players);
    if (N<int>(N_IS_PAUSE_MENU_ACTIVE) || N<int>(N_IS_HUD_HIDDEN) || N<int>(N_IS_RADAR_HIDDEN) || gta::MenuUp() || N<int>(N_IS_ENTITY_DEAD, gta::PlayerPed(), 0) || (g_info && now - g_infoAt > 10000)) SetInfo(0);
    if (N<int>(N_IS_PAUSE_MENU_ACTIVE) || N<int>(N_IS_HUD_HIDDEN)) return;
    if (gta::JustPressed(kMultiplayerInfo) && !gta::MenuUp() && !N<int>(N_IS_RADAR_HIDDEN)) {
        if (g_info == 1 && players.size() > 16 && g_page == 0) { g_page = 1; g_infoAt = now; }
        else SetInfo(g_info == 0 ? 1 : g_info == 1 ? 2 : 0);
    }
    if (g_info) ShowMoney(500);   // the balances stay while either is up
    if (g_native) Display(now < g_showUntil);
    else if (now < g_showUntil) {
        float s = N<float>(N_GET_SAFE_ZONE_SIZE), m = (1.f - (s < 0.85f || s > 1.f ? 1.f : s)) * 0.5f, right = 1.f - m - 0.004f;
        gta::Text(Money(bank), right, m + 0.008f, 0.56f, gta::kWhite, 2, 7, right);
        gta::Text(Money(wallet), right, m + 0.044f, 0.56f, gta::Color{114, 204, 114, 255}, 2, 7, right);
    }

    if (g_info == 1) PlayerCard(players);
    (void)status;
}

}  // namespace hud
