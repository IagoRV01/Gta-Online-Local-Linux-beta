// Gori Online (native ScriptHookV .asi) — makes GTA V story mode feel like GTA Online.
//  1. Living world: busier streets, more police, Online-style events (armored trucks, crate drops).
//  2. Online map and interiors: apartments, stilt houses, mansions, casino penthouse, CEO offices,
//     clubhouses, MC labs, bunkers, hangars, facilities, nightclubs, arcades, auto shop, agency,
//     vehicle warehouse and the Kosatka. Buy them on Dynasty 8 / Maze Bank Foreclosures, walk in.
//  3. Businesses (supplies, production, safes, sell missions) and heists (preps + finale).
//  4. The whole Online vehicle catalogue on the in-game websites (Legendary, SSASA, Warstock...).
//  5. Isla Neón, the island from goricito.cc: a real map DLC (IslandBuilder) west of Los Santos;
//     this mod adds its traffic, people, parked vehicles and activities.
//  7. Online-style garages in every property: drive in to store a car, pick one and drive out.
//     Every modification (paint, wheels, neon, tint, livery, extras...) is saved.
//  6. Online interface: interaction menu on M (or hold Back on a controller), RP and rank bar.
// No .NET needed (works under Proton). Saves to GoriOnline.ini next to GTA5.exe, logs to GoriOnline.log.
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdarg>
#include <cstdlib>
#include <cmath>
#include <string>
#include <vector>
#include <initializer_list>
#include <fstream>
#include <map>
#include <set>
#include <deque>
#include <ctime>
#include <algorithm>
#include <random>
#include <functional>
#include <type_traits>
#include "nativehashes.h"
#include "vehicles_data.h"
#include "island_data.h"
#include "island_life.h"
#include "acts_data.h"
#include "seatfit.h"      // IslandBuilder scripts/seatfit.py
#include "fires_data.h"
#include "mhc_data.h"
#include "mhc_hide.h"
#include "dc_data.h"
#include "plaza_data.h"
#include "hawick_data.h"   // Hawick Gardens (IslandBuilder Hawick.cs)

// ---------------------------------------------------------------- ScriptHookV bindings
typedef void (*KeyboardHandler)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL);
static void (*shv_scriptRegister)(HMODULE, void (*)());
static void (*shv_scriptUnregister)(HMODULE);
static void (*shv_scriptWait)(DWORD);
static void (*shv_nativeInit)(uint64_t);
static void (*shv_nativePush64)(uint64_t);
static uint64_t *(*shv_nativeCall)();
static void (*shv_keyboardRegister)(KeyboardHandler);
static void (*shv_keyboardUnregister)(KeyboardHandler);
static int (*shv_worldGetAllPeds)(int *, int);
static int (*shv_worldGetAllVehicles)(int *, int);

static bool BindScriptHook() {
    HMODULE h = GetModuleHandleA("ScriptHookV.dll");
    if (!h) h = LoadLibraryA("ScriptHookV.dll");
    if (!h) return false;
#define BIND(var, name) var = reinterpret_cast<decltype(var)>(GetProcAddress(h, name)); if (!var) return false;
    BIND(shv_scriptRegister, "?scriptRegister@@YAXPEAUHINSTANCE__@@P6AXXZ@Z");
    BIND(shv_scriptUnregister, "?scriptUnregister@@YAXPEAUHINSTANCE__@@@Z");
    BIND(shv_scriptWait, "?scriptWait@@YAXK@Z");
    BIND(shv_nativeInit, "?nativeInit@@YAX_K@Z");
    BIND(shv_nativePush64, "?nativePush64@@YAX_K@Z");
    BIND(shv_nativeCall, "?nativeCall@@YAPEA_KXZ");
    BIND(shv_keyboardRegister, "?keyboardHandlerRegister@@YAXP6AXKGEHHHH@Z@Z");
    BIND(shv_keyboardUnregister, "?keyboardHandlerUnregister@@YAXP6AXKGEHHHH@Z@Z");
    BIND(shv_worldGetAllPeds, "?worldGetAllPeds@@YAHPEAHH@Z");
    shv_worldGetAllVehicles = reinterpret_cast<decltype(shv_worldGetAllVehicles)>(GetProcAddress(h, "?worldGetAllVehicles@@YAHPEAHH@Z"));
#undef BIND
    return true;
}

struct Vec3 { float x; uint32_t _a; float y; uint32_t _b; float z; uint32_t _c; };
static Vec3 V3(float x, float y, float z) { Vec3 v{}; v.x = x; v.y = y; v.z = z; return v; }

template <typename T> static inline void Push(T v) {
    static_assert(sizeof(T) <= 8, "native arg too big");
    uint64_t u = 0; std::memcpy(&u, &v, sizeof(T)); shv_nativePush64(u);
}
template <typename R = void, typename... A> static inline R N(uint64_t hash, A... args) {
    shv_nativeInit(hash);
    (Push(args), ...);
    uint64_t *r = shv_nativeCall();
    if constexpr (!std::is_void_v<R>) { R out; std::memcpy(&out, r, sizeof(R)); return out; }
}
static inline bool NB(int v) { return v != 0; }
// g_everyFrame: run once at the start of every frame the script gets (right after each yield, wherever it is). A render
// target's drawing has to be there every frame: a frame without it is black, and any Wait inside the main loop's
// functions (a model load, a fade) used to cost one (Arena War's podium wheel, 2026-11-15)
static void (*g_everyFrame)() = nullptr;
static void Wait(DWORD ms) { shv_scriptWait(ms); if (g_everyFrame) g_everyFrame(); }

static uint32_t Joaat(const char *s) {
    uint32_t h = 0;
    for (; *s; ++s) { char c = *s; if (c >= 'A' && c <= 'Z') c += 32; h += (uint8_t)c; h += h << 10; h ^= h >> 6; }
    h += h << 3; h ^= h >> 11; h += h << 15;
    return h;
}
static uint32_t ModelHash(const std::string &m) {
    if (m.rfind("0x", 0) == 0) return (uint32_t)std::strtoul(m.c_str() + 2, nullptr, 16);
    if (!m.empty() && m.find_first_not_of("0123456789") == std::string::npos) return (uint32_t)std::strtoul(m.c_str(), nullptr, 10);   // Rockstar's race files
    return Joaat(m.c_str());
}

static std::string Money(long long v) {
    std::string s = std::to_string(v < 0 ? -v : v), out;
    int n = 0;
    for (int i = (int)s.size() - 1; i >= 0; --i) { out.insert(out.begin(), s[i]); if (++n % 3 == 0 && i > 0) out.insert(out.begin(), ','); }
    return std::string(v < 0 ? "-$" : "$") + out;
}
static std::vector<std::string> Split(const std::string &s, char sep) {
    std::vector<std::string> out; std::string cur;
    for (char c : s) { if (c == sep) { out.push_back(cur); cur.clear(); } else cur += c; }
    out.push_back(cur);
    return out;
}

static std::string g_dir, g_iniPath;
static void Log(const char *fmt, ...) {
    static FILE *f = nullptr;
    if (!f) f = std::fopen((g_dir + "GoriOnline.log").c_str(), "w");
    if (!f) return;
    va_list ap; va_start(ap, fmt); std::vfprintf(f, fmt, ap); va_end(ap);
    std::fputc('\n', f); std::fflush(f);
}

static unsigned g_rand = 12345;
static int Rand(int n) { g_rand = g_rand * 1103515245u + 12345u; return n <= 0 ? 0 : (int)((g_rand >> 8) % (unsigned)n); }

// ---------------------------------------------------------------- Game helpers
static int Me() { return N<int>(N_PLAYER_PED_ID); }
static int Player() { return N<int>(N_PLAYER_ID); }
static int Now() { return N<int>(N_GET_GAME_TIMER); }
static Vec3 Pos(int e) { return N<Vec3>(N_GET_ENTITY_COORDS, e, 1); }
static float Dist(const Vec3 &a, const Vec3 &b) { float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z; return std::sqrt(dx * dx + dy * dy + dz * dz); }
static float Dist2(const Vec3 &a, const Vec3 &b) { float dx = a.x - b.x, dy = a.y - b.y; return std::sqrt(dx * dx + dy * dy); }
static bool Exists(int e) { return e != 0 && NB(N<int>(N_DOES_ENTITY_EXIST, e)); }
static bool Dead(int e) { return NB(N<int>(N_IS_ENTITY_DEAD, e, 0)); }
static bool InAnyVehicle() { return NB(N<int>(N_IS_PED_IN_ANY_VEHICLE, Me(), 0)); }
static int MyVehicle() { return InAnyVehicle() ? N<int>(N_GET_VEHICLE_PED_IS_IN, Me(), 0) : 0; }
// the frontend's buttons (group 2), also while a screen of ours has every control disabled: a menu reads its own buttons there
static bool PadJust(int c) { return NB(N<int>(N_IS_CONTROL_JUST_PRESSED, 2, c)) || NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 2, c)); }
static bool PadHeld(int c) { return NB(N<int>(N_IS_CONTROL_PRESSED, 2, c)) || NB(N<int>(N_IS_DISABLED_CONTROL_PRESSED, 2, c)); }
static bool g_padLog = false;   // test: "padlog 1"
static void PadLogTick() {
    if (!g_padLog) return;
    static int was[230] = {};
    for (int c = 187; c <= 217; ++c) {
        int v = (NB(N<int>(N_IS_CONTROL_PRESSED, 2, c)) ? 1 : 0) | (NB(N<int>(N_IS_DISABLED_CONTROL_PRESSED, 2, c)) ? 2 : 0) | (PadJust(c) ? 4 : 0);
        if (v != was[c]) { Log("pad: control %d %d -> %d (frame %d)", c, was[c], v, N<int>(N_GET_FRAME_COUNT)); was[c] = v; }
    }
}
static bool JustPressed(int control) { return NB(N<int>(N_IS_CONTROL_JUST_PRESSED, 0, control)); }
static bool UsingPad() { return !NB(N<int>(N_IS_USING_KEYBOARD_AND_MOUSE, 2)); }
// the lift's second choice, the garage: INPUT_CONTEXT_SECONDARY (Q, D-pad left). It was CELLPHONE_RIGHT, which on a pad
// is D-pad right like INPUT_CONTEXT (the street), so a pad could never reach the garage (2026-11-23)
static const int GARAGE_KEY = 52;
// at the lift / front door: Q is also cover (it pressed you against the door and the garage never came, 2026-11-23), so no
// cover there, and the press is read even while the game holds the control
static bool GarageKeyPressed() {
    N(N_DISABLE_CONTROL_ACTION, 0, 44, 1);
    return NB(N<int>(N_IS_CONTROL_JUST_PRESSED, 0, GARAGE_KEY)) || NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 0, GARAGE_KEY));
}
static const char *GARAGE_HELP = "~n~Press ~INPUT_CONTEXT_SECONDARY~ to go to the garage.";

// what a contact says (`Lester: "..."`) comes as a text message, with their picture, name and subject, as Online's do
static bool ContactSays(const std::string &text) {
    struct Who { const char *name, *pic, *sub; };
    static const Who WHO[] = {
        {"Lester", "CHAR_LESTER", "Heist"}, {"Merryweather", "CHAR_MP_MERRYWEATHER", "Merryweather Security"}, {"Salvage Yard", "CHAR_YUSUF", "Vehicle Robbery"},
        {"Bail Office", "CHAR_MAUDE", "Bounty"}, {"Garment Factory", "CHAR_AGENT", "The FIB Files"}, {"~b~Knoway~s~", "CHAR_TAXI", "Your ride"},
    };
    for (const Who &w : WHO) {
        size_t n = std::strlen(w.name);
        if (text.compare(0, n, w.name) || text.compare(n, 2, ": ")) continue;
        N(N_REQUEST_STREAMED_TEXTURE_DICT, w.pic, 0);
        std::string pic = NB(N<int>(N_HAS_STREAMED_TEXTURE_DICT_LOADED, w.pic)) ? w.pic : "";
        for (int i = 0; pic.empty() && i < 20; ++i) { Wait(25); if (NB(N<int>(N_HAS_STREAMED_TEXTURE_DICT_LOADED, w.pic))) pic = w.pic; }
        if (pic.empty()) return false;
        std::string t = text.substr(n + 2), who = w.name;
        if (t.size() > 1 && t.front() == '"' && t.back() == '"') t = t.substr(1, t.size() - 2);
        if (who[0] == '~') who = who.substr(3, who.size() - 6);
        N(N_BEGIN_TEXT_COMMAND_THEFEED_POST, t.size() > 95 ? "TWOSTRINGS" : "STRING");
        size_t cut = t.size();
        if (t.size() > 95) { cut = t.rfind(' ', 94); if (cut == std::string::npos) cut = 94; else ++cut; }
        N(N_ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME, t.substr(0, cut).c_str());
        if (cut < t.size()) N(N_ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME, t.substr(cut, 99).c_str());
        N(N_END_TEXT_COMMAND_THEFEED_POST_MESSAGETEXT, pic.c_str(), pic.c_str(), 1, 1, who.c_str(), w.sub);
        N(N_END_TEXT_COMMAND_THEFEED_POST_TICKER, 0, 1);
        N(N_SET_STREAMED_TEXTURE_DICT_AS_NO_LONGER_NEEDED, w.pic);
        N(N_PLAY_SOUND_FRONTEND, -1, "Text_Arrive_Tone", "Phone_SoundSet_Default", 0);
        return true;
    }
    return false;
}
static void Notify(const std::string &text) {
    if (text.size() > 8 && text.find(": ") < 24 && ContactSays(text)) return;
    N(N_BEGIN_TEXT_COMMAND_THEFEED_POST, "STRING");
    N(N_ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME, text.c_str());
    N<int>(N_END_TEXT_COMMAND_THEFEED_POST_TICKER, 0, 1);
}
static void Subtitle(const std::string &text, int ms) {
    N(N_BEGIN_TEXT_COMMAND_PRINT, "STRING");
    N(N_ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME, text.c_str());
    N(N_END_TEXT_COMMAND_PRINT, ms, 1);
}
static int g_helpFrame = -9;      // the last frame somebody showed a help text
static void Help(const char *text) {
    g_helpFrame = N<int>(N_GET_FRAME_COUNT);
    // a text component holds 99 characters: longer help goes in up to three, cut between the ~tokens~
    std::string s(text);
    std::vector<std::string> parts;
    for (size_t at = 0; at < s.size() && parts.size() < 3;) {
        size_t n = std::min<size_t>(90, s.size() - at);
        if (at + n < s.size()) {
            int tildes = 0;
            for (size_t i = at; i < at + n; ++i) tildes += s[i] == '~';
            if (tildes % 2) n = s.rfind('~', at + n - 1) - at;
            // and not in the middle of a word (the parts are shown with a gap between them: "Anothe r turret"): back to the
            // last space, or to the start of the last ~token~
            else if (s[at + n - 1] != ' ' && s[at + n - 1] != '~' && s[at + n] != ' ' && s[at + n] != '~') {
                size_t sp = s.find_last_of(" ~", at + n - 1);
                if (sp != std::string::npos && sp > at + 30) {
                    if (s[sp] == ' ') n = sp + 1 - at;
                    else { int td = 0; for (size_t i = at; i <= sp; ++i) td += s[i] == '~'; n = (td % 2 ? sp : sp + 1) - at; }
                }
            }
        }
        parts.push_back(s.substr(at, n));
        at += n;
    }
    N(N_BEGIN_TEXT_COMMAND_DISPLAY_HELP, parts.size() == 3 ? "THREESTRINGS" : parts.size() == 2 ? "TWOSTRINGS" : "STRING");
    for (auto &p : parts) N(N_ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME, p.c_str());
    N(N_END_TEXT_COMMAND_DISPLAY_HELP, 0, 0, 0, -1);
}
static void Help(const std::string &text) { Help(text.c_str()); }
static void Sound(const char *name, const char *set) { N(N_PLAY_SOUND_FRONTEND, -1, name, set, 0); }

static void Rect(float x, float y, float w, float h, int r, int g, int b, int a) { N(N_DRAW_RECT, x, y, w, h, r, g, b, a, 0); }
// align: 0 centre, 1 left, 2 right (wrapEnd used for right alignment)
static void Text(const std::string &t, float x, float y, float scale, int font, int r, int g, int b, int a, int align, float wrapEnd = 1.0f, bool outline = false) {
    N(N_SET_TEXT_FONT, font);
    N(N_SET_TEXT_SCALE, scale, scale);
    N(N_SET_TEXT_COLOUR, r, g, b, a);
    N(N_SET_TEXT_JUSTIFICATION, align == 0 ? 0 : align == 1 ? 1 : 2);
    if (align == 2) N(N_SET_TEXT_WRAP, 0.0f, wrapEnd);
    N(N_SET_TEXT_DROPSHADOW, 0, 0, 0, 0, 0);
    if (outline) N(N_SET_TEXT_OUTLINE);
    N(N_BEGIN_TEXT_COMMAND_DISPLAY_TEXT, "STRING");
    N(N_ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME, t.c_str());
    N(N_END_TEXT_COMMAND_DISPLAY_TEXT, x, y, 0);
}
static void Text3D(const Vec3 &p, const std::string &t) {
    float sx = 0.f, sy = 0.f;
    if (NB(N<int>(N_GET_SCREEN_COORD_FROM_WORLD_COORD, p.x, p.y, p.z, &sx, &sy))) Text(t, sx, sy, 0.4f, 4, 255, 255, 255, 255, 0, 1.0f, true);
}
static void Marker(const Vec3 &p, int r, int g, int b) {
    N(N_DRAW_MARKER, 1, p.x, p.y, p.z - 1.0f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.4f, 1.4f, 0.8f, r, g, b, 150, 0, 0, 2, 0, (const char *)nullptr, (const char *)nullptr, 0);
}

static bool LoadModel(uint32_t m) {
    if (!NB(N<int>(N_IS_MODEL_IN_CDIMAGE, m)) || !NB(N<int>(N_IS_MODEL_VALID, m))) return false;
    N(N_REQUEST_MODEL, m);
    for (int i = 0; i < 100 && !NB(N<int>(N_HAS_MODEL_LOADED, m)); ++i) Wait(50);
    return NB(N<int>(N_HAS_MODEL_LOADED, m));
}
static float GroundAt(float x, float y, float zTop, float fallback) {
    float out = 0.f;
    if (NB(N<int>(N_GET_GROUND_Z_FOR_3D_COORD, x, y, zTop, &out, 0, 0))) return out;
    return fallback;
}

static void NameBlip(int b, const std::string &name) {
    N(N_BEGIN_TEXT_COMMAND_SET_BLIP_NAME, "STRING");
    N(N_ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME, name.c_str());
    N(N_END_TEXT_COMMAND_SET_BLIP_NAME, b);
}
// the job session (JobSession.inc): blips made while in a job are the job's; the transition in and out
static bool InActivity();
static std::set<int> g_jobBlips;
static bool g_jobSky = false;   // Online's flight up/down is on: no fades meanwhile
static void JobSkyUp();
static void JobSkyDown();
static void JobEnter();
static bool Freemode();
static int g_jobStartedAt = 0;   // when the current job's session began
static void JobCelebrate(const std::string &job, int position, bool passed, int timeMs, int rpBefore, int rpGained, long long cash, const std::string &why = "");
static int g_celPbBy = -1;
struct CelHeistRow { float from, to; std::string title, desc, sub, right; int icon, sound, titleNumber; };   // a line of a heist's end screen
struct CelHeist { bool on = false; std::vector<CelHeistRow> rows; };
static CelHeist g_celHeist;   // the next end screen is a heist finale's
static int g_celShowMs = 9000;   // how long the last end screen shows
static int g_celWave = -1; static bool g_celWaveSurvived = false;   // the next end screen's wave (a survival's): reached, or all survived   // the next end screen's time is a personal best, by this many ms (a race's); -1: just the time
static bool JobCelebrating();
static int AddBlip(int ent, int sprite, int colour, const char *name) {
    int b = N<int>(N_ADD_BLIP_FOR_ENTITY, ent);
    if (InActivity()) g_jobBlips.insert(b);
    N(N_SET_BLIP_SPRITE, b, sprite);
    N(N_SET_BLIP_COLOUR, b, colour);
    NameBlip(b, name);
    return b;
}
static int CoordBlip(const Vec3 &p, int sprite, int colour, const std::string &name, bool shortRange) {
    int b = N<int>(N_ADD_BLIP_FOR_COORD, p.x, p.y, p.z);
    if (InActivity()) g_jobBlips.insert(b);
    N(N_SET_BLIP_SPRITE, b, sprite);
    N(N_SET_BLIP_COLOUR, b, colour);
    N(N_SET_BLIP_AS_SHORT_RANGE, b, shortRange ? 1 : 0);
    NameBlip(b, name);
    return b;
}
static void RemoveBlip(int &b) { if (b && NB(N<int>(N_DOES_BLIP_EXIST, b))) N(N_REMOVE_BLIP, &b); b = 0; }
static void ForgetEntity(int &e) {
    if (Exists(e)) N(N_SET_ENTITY_AS_NO_LONGER_NEEDED, &e);
    e = 0;
}
static void DeleteEntity(int &e) {
    if (Exists(e)) { N(N_SET_ENTITY_AS_MISSION_ENTITY, e, 1, 1); N(N_DELETE_ENTITY, &e); }
    e = 0;
}

// Online's big messages, with its own movies and its own way out (the shard folds away in its colour):
//   SH_BIG  MP_BIG_MESSAGE_FREEMODE, across the screen: a wave, the end of something
//   SH_MID  MIDSIZED_MESSAGE, the freemode one: something delivered, sold, bought, a point scored
//   SH_RANK the rank up one, on Online's blue
enum { SH_AUTO, SH_BIG, SH_MID, SH_RANK };
static int g_shard = 0, g_shardMid = 0, g_shardBig = 0, g_shardUntil = 0, g_shardOut = 0, g_shardColour = 0; static bool g_shardLeaving = false;
static int ShardColour(const std::string &t) {   // the HUD colour of its leading ~x~
    if (t.size() < 3 || t[0] != '~') return 2;
    switch (t[1]) { case 'g': return 18; case 'r': return 6; case 'y': return 12; case 'b': return 116; case 'o': return 15; case 'p': return 21; default: return 2; }
}
static void Shard(const std::string &title, const std::string &sub, int style = SH_AUTO, int back = 116) {
    if (style == SH_AUTO) {
        static const char *MID[] = {"DELIVERED", "PURCHASED", "SOLD", "COMPLETE", "COLLECTED", "SALVAGED", "CAPTURED", "SCORED", "SABOTAGE", "GOAL", "ROUND", "LUCKY WHEEL", "ARENA WAR", "BOOM"};
        style = SH_BIG;
        for (auto m : MID) if (title.find(m) != std::string::npos) style = SH_MID;
    }
    int &movie = style == SH_MID ? g_shardMid : g_shardBig;
    if (!movie || !NB(N<int>(N_HAS_SCALEFORM_MOVIE_LOADED, movie))) movie = N<int>(N_REQUEST_SCALEFORM_MOVIE, style == SH_MID ? "MIDSIZED_MESSAGE" : "MP_BIG_MESSAGE_FREEMODE");
    for (int i = 0; i < 40 && !NB(N<int>(N_HAS_SCALEFORM_MOVIE_LOADED, movie)); ++i) Wait(25);
    g_shard = movie; g_shardColour = ShardColour(title); g_shardLeaving = false;
    N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, movie, style == SH_MID ? "SHOW_SHARD_MIDSIZED_MESSAGE" : style == SH_RANK ? "SHOW_SHARD_RANKUP_MP_MESSAGE" : "SHOW_SHARD_WASTED_MP_MESSAGE");
    N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_TEXTURE_NAME_STRING, title.c_str());
    N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_TEXTURE_NAME_STRING, sub.c_str());
    if (style == SH_MID) { N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, 2); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_BOOL, 1); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_BOOL, sub.size() < 60 ? 0 : 1); }
    if (style == SH_RANK) N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, back);   // its background: Online's blue
    N(N_END_SCALEFORM_MOVIE_METHOD);
    g_shardUntil = Now() + (style == SH_MID ? 5500 : 6000); g_shardOut = g_shardUntil - 600;
    if (style == SH_MID) N(N_PLAY_SOUND_FRONTEND, -1, "Shard_Appear", "GTAO_FM_Events_Soundset", 0);
}
static void DrawShard() {
    int now = Now();
    if (!g_shard) return;
    if (now >= g_shardUntil) { N(N_SET_SCALEFORM_MOVIE_AS_NO_LONGER_NEEDED, &g_shard); if (g_shardMid) { N(N_SET_SCALEFORM_MOVIE_AS_NO_LONGER_NEEDED, &g_shardMid); } g_shard = g_shardMid = g_shardBig = 0; return; }
    if (now >= g_shardOut && !g_shardLeaving) {
        g_shardLeaving = true;
        N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, g_shard, "SHARD_ANIM_OUT");
        N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, g_shardColour); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_FLOAT, 0.33f);
        N(N_END_SCALEFORM_MOVIE_METHOD);
        if (g_shard == g_shardMid) N(N_PLAY_SOUND_FRONTEND, -1, "Shard_Disappear", "GTAO_FM_Events_Soundset", 0);
    }
    N(N_DRAW_SCALEFORM_MOVIE_FULLSCREEN, g_shard, 255, 255, 255, 255, 0);
}
// Online's wait notice, bottom right with the turning wheel: call it every frame while it lasts
static std::string g_spinText; static int g_spinAt = 0;
static void Spinner(const std::string &text) {
    if (text != g_spinText || !NB(N<int>(N_BUSYSPINNER_IS_ON))) {
        N(N_BEGIN_TEXT_COMMAND_BUSYSPINNER_ON, "STRING"); N(N_ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME, text.c_str()); N(N_END_TEXT_COMMAND_BUSYSPINNER_ON, 4);
        g_spinText = text;
    }
    g_spinAt = Now();
}
static void SpinnerTick() { if (!g_spinText.empty() && Now() - g_spinAt > 250) { N(N_BUSYSPINNER_OFF); g_spinText.clear(); } }
// the SPIN_THE_WHEEL test movie (stw command), drawn full screen while it is on
static int g_stw = 0, g_stwUntil = 0;
static int g_stwRt = 0, g_stwRtFull = 1; static bool g_stwRtOn = false;   // stw rt <name>: drawn on that named render target instead (the VIP box's roulette screen); stw rtmode 0|1
static void DrawStw() {
    if (!g_stw || Now() >= g_stwUntil) return;
    if (!g_stwRtOn) { N(N_DRAW_SCALEFORM_MOVIE_FULLSCREEN, g_stw, 255, 255, 255, 255, 0); return; }
    N(N_SET_TEXT_RENDER_ID, g_stwRt); N(N_SET_SCRIPT_GFX_DRAW_ORDER, 4); N(N_SET_SCRIPT_GFX_DRAW_BEHIND_PAUSEMENU, 1);
    if (g_stwRtFull == 2) N(N_DRAW_RECT, 0.5f, 0.5f, 1.f, 1.f, 255, 0, 0, 255, 0);   // (is the render target there at all)
    else if (g_stwRtFull == 3) N(N_DRAW_RECT, 0.25f, 0.25f, 0.5f, 0.5f, 0, 255, 0, 255, 0);
    else if (g_stwRtFull) N(N_DRAW_SCALEFORM_MOVIE_FULLSCREEN, g_stw, 255, 255, 255, 255, 0);
    else N(N_DRAW_SCALEFORM_MOVIE, g_stw, 0.5f, 0.5f, 1.0f, 1.0f, 255, 255, 255, 255, 0);
    N(N_SET_TEXT_RENDER_ID, N<int>(N_GET_DEFAULT_SCRIPT_RENDERTARGET_RENDER_ID));
}

// ---------------------------------------------------------------- Interiors (from bob74_ipl's data)
// sets: "entity_set;entity_set:tint;..."
struct InteriorDef { const char *id; float x, y, z, h; const char *ipls; const char *sets; };
#define MANSION_SETS "set_style_cali;set_elev_cali;set_art_coastal;set_trophy_planter;set_shelving_planter;set_wallpaper_deco;set_style_cali_tint:0;set_ai_tablets_03;set_pet_cat;set_pet_dog"
#define WEED_SETS "weed_upgrade_equip;weed_security_upgrade;weed_production;weed_set_up;weed_drying;weed_chairs;" \
    "weed_growtha_stage3;weed_growthb_stage3;weed_growthc_stage3;weed_growthd_stage3;weed_growthe_stage3;weed_growthf_stage3;weed_growthg_stage3;weed_growthh_stage3;weed_growthi_stage3;" \
    "light_growtha_stage23_upgrade;light_growthb_stage23_upgrade;light_growthc_stage23_upgrade;light_growthd_stage23_upgrade;light_growthe_stage23_upgrade;" \
    "light_growthf_stage23_upgrade;light_growthg_stage23_upgrade;light_growthh_stage23_upgrade;light_growthi_stage23_upgrade"
static const InteriorDef INTERIORS[] = {
    {"hl_delperro", -1462.28f, -539.63f, 72.44f, 35.f, "mpbusiness_int_placement_interior_v_mp_apt_h_01_milo_", ""},
    {"hl_richards", -914.90f, -374.87f, 112.67f, 115.f, "mpbusiness_int_placement_interior_v_mp_apt_h_01_milo__1", ""},
    {"hl_tinsel", -609.57f, 51.28f, 96.60f, 0.f, "mpbusiness_int_placement_interior_v_mp_apt_h_01_milo__2", ""},
    {"hl_eclipse", -778.51f, 331.32f, 210.40f, 0.f, "mpbusiness_int_placement_interior_v_mp_apt_h_01_milo__3", ""},
    {"hl_integrity", -22.61f, -590.14f, 78.43f, 70.f, "mpbusiness_int_placement_interior_v_mp_apt_h_01_milo__4", ""},
    {"apt_iw30", -35.31f, -580.42f, 88.71f, 70.f, "", ""},
    {"apt_dp7", -1477.14f, -538.75f, 55.53f, 35.f, "", ""},
    {"house1", -169.29f, 486.49f, 137.44f, 190.f, "", ""},
    {"house2", 340.94f, 437.18f, 149.39f, 110.f, "", ""},
    {"house3", 373.02f, 416.11f, 145.70f, 15.f, "", ""},
    {"house4", -676.13f, 588.61f, 145.17f, 40.f, "", ""},
    {"house5", -763.11f, 615.91f, 144.14f, 290.f, "", ""},
    {"house6", -857.80f, 682.56f, 152.65f, 0.f, "", ""},
    {"house7", 120.50f, 549.95f, 184.10f, 180.f, "", ""},
    {"house8", -1288.0f, 440.75f, 97.69f, 0.f, "", ""},
    {"house_low", 261.46f, -998.82f, -99.01f, 0.f, "", ""},
    {"house_mid", 347.27f, -999.30f, -99.20f, 0.f, "", ""},
    {"exec1", -787.78f, 334.92f, 215.84f, 0.f, "apa_v_mp_h_01_a", ""},
    {"exec2", -773.23f, 322.83f, 194.89f, 0.f, "apa_v_mp_h_04_b", ""},
    {"exec3", -787.78f, 334.92f, 186.11f, 0.f, "apa_v_mp_h_07_c", ""},
    {"office_arc", -141.20f, -620.91f, 168.82f, 0.f, "ex_dt1_02_office_02b", "office_chairs"},
    {"office_mbt", -75.85f, -826.99f, 243.39f, 0.f, "ex_dt1_11_office_02b", "office_chairs"},
    {"office_lom", -1579.76f, -565.07f, 108.52f, 0.f, "ex_sm_13_office_02b", "office_chairs"},
    {"office_mbw", -1392.67f, -480.47f, 72.04f, 0.f, "ex_sm_15_office_02b", "office_chairs"},
    {"clubhouse1", 1107.04f, -3157.40f, -37.52f, 0.f, "bkr_biker_interior_placement_interior_0_biker_dlc_int_01_milo",
     "walls_02:3;furnishings_01:3;decorative_01;mural_01;gun_locker;mod_booth"},
    {"clubhouse2", 998.48f, -3164.71f, -38.91f, 0.f, "bkr_biker_interior_placement_interior_1_biker_dlc_int_02_milo",
     "walls_01:2;lower_walls_default:2;furnishings_02;decorative_02;mural_09;gun_locker;mod_booth"},
    {"meth", 1009.5f, -3196.6f, -38.99f, 0.f, "bkr_biker_interior_placement_interior_2_biker_dlc_int_ware01_milo",
     "meth_lab_upgrade;meth_lab_setup;meth_lab_security_high;meth_lab_production"},
    {"weed", 1051.49f, -3196.54f, -39.15f, 0.f, "bkr_biker_interior_placement_interior_3_biker_dlc_int_ware02_milo", WEED_SETS},
    {"coke", 1093.6f, -3196.6f, -39.0f, 0.f, "bkr_biker_interior_placement_interior_4_biker_dlc_int_ware03_milo",
     "set_up;equipment_upgrade;coke_press_upgrade;production_upgrade;table_equipment_upgrade;security_high;coke_cut_01;coke_cut_02;coke_cut_03"},
    {"cash", 1121.90f, -3195.34f, -40.40f, 0.f, "bkr_biker_interior_placement_interior_5_biker_dlc_int_ware04_milo",
     "counterfeit_upgrade_equip;counterfeit_security;dryera_on;dryerb_on;dryerc_on;dryerd_on;money_cutter;counterfeit_setup;counterfeit_cashpile100a;counterfeit_cashpile100b;counterfeit_cashpile100c;counterfeit_cashpile100d"},
    {"docs", 1165.0f, -3196.6f, -39.01f, 0.f, "bkr_biker_interior_placement_interior_6_biker_dlc_int_ware05_milo",
     "interior_upgrade;equipment_upgrade;security_high;production;set_up;clutter;chair01;chair02;chair03;chair04;chair05;chair06;chair07"},
    {"bunker", 899.55f, -3246.04f, -98.04f, 0.f, "gr_grdlc_interior_placement_interior_1_grdlc_int_02_milo_",
     "Bunker_Style_A;upgrade_bunker_set;security_upgrade;Office_Upgrade_set;gun_locker_upgrade;gun_range_lights"},
    {"hangar", -1266.80f, -3014.84f, -48.49f, 0.f, "sm_smugdlc_interior_placement_interior_0_smugdlc_int_01_milo_",
     "set_tint_shell:1;set_crane_tint:1;set_floor_2;set_floor_decal_1:1;set_lighting_hangar_a;set_lighting_wall_neutral;set_modarea:1;set_office_modern;set_bedroom_modern;set_bedroom_tint:1;set_bedroom_blinds_open"},
    {"facility", 345.0f, 4842.0f, -59.5f, 0.f, "xm_x17dlc_int_placement_interior_33_x17dlc_int_02_milo_",
     "set_int_02_shell:1;set_int_02_decal_01;set_int_02_lounge3:1;set_int_02_sleep3:1;set_int_02_security:1;set_int_02_cannon:1;Set_Int_02_outfit_khanjali;set_int_02_trophy1;set_int_02_trophy_iaa;set_int_02_trophy_sub:1;set_int_02_clutter1;set_int_02_clutter2"},
    {"nightclub", -1569.33f, -3017.28f, -74.41f, 0.f, "ba_int_placement_ba_interior_0_dlc_int_01_ba_milo_",
     "Int01_ba_clubname_01;Int01_ba_Style02;Int01_ba_style02_podium;Int01_ba_equipment_setup;Int01_ba_equipment_upgrade;Int01_ba_security_upgrade;Int01_ba_dj04;DJ_04_Lights_02;Int01_ba_bar_content;Int01_ba_booze_01;Int01_ba_booze_02;Int01_ba_booze_03;Int01_ba_trophy01"},
    {"arcade", 2732.0f, -380.0f, -49.0f, 0.f, "",
     "entity_set_constant_geometry;entity_set_arcade_set_ceiling_flat;entity_set_mural_option_05;entity_set_floor_option_01;entity_set_arcade_set_trophy_claw;entity_set_arcade_set_trophy_teller;entity_set_arcade_set_trophy_gunner;entity_set_arcade_set_trophy_brawler;entity_set_arcade_set_trophy_cabs;entity_set_plushie_01;entity_set_plushie_07;entity_set_plushie_08;entity_set_plushie_09;entity_set_big_screen;entity_set_screens"},
    {"autoshop", -1350.0f, 160.0f, -99.0f, 0.f, "",
     "entity_set_bedroom;entity_set_bombs;entity_set_car_lift_cutscene;entity_set_car_lift_default;entity_set_car_lift_purchase;entity_set_drive;entity_set_ecu;entity_set_IAA;entity_set_jammers;entity_set_laptop;entity_set_lightbox;entity_set_plate;entity_set_scope;entity_set_style_9;entity_set_thermal;entity_set_tints;entity_set_train;entity_set_virus"},
    {"agency", -1021.86f, -427.75f, 68.96f, 0.f, "sf_fixeroffice_bh1_05",
     "Entity_Set_Standard_Office;Entity_Set_Wpaper_8;Entity_Set_Moving;Entity_Set_Tint_AG;Entity_Set_Spare_Seats;Entity_Set_Player_Seats;Entity_Set_Player_Desk"},
    {"penthouse", 976.64f, 70.30f, 115.16f, 0.f, "vw_casino_penthouse",
     "Set_Pent_Tint_Shell:1;Set_Pent_Pattern_01:1;Set_Pent_Spa_Bar_Open;Set_Pent_Media_Bar_Open;Set_Pent_Dealer"},
    {"kosatka", 1560.9f, 387.6f, -50.68f, 180.f, "", "entity_set_weapons;entity_set_guide;entity_set_hatch_lights_on"},
    // special vehicles (am_mp_armory_aircraft / am_mp_hacker_truck / am_mp_armory_truck): where GTA Online puts you inside
    {"avenger", -872.92f, -2767.77f, -50.0f, 89.25f, "", "SHELL_TINT:1;CONTROL_1;CONTROL_2;CONTROL_3;WEAPONS_MOD;VEHICLE_MOD;touch_screen;thruster_dock"},
    {"terrorbyte", -1419.86f, -3012.39f, -80.0f, 91.44f, "", "Int_03_ba_Design_01;Int_03_ba_Tint:1;Int_03_ba_Light_Rig1;Int_03_ba_drone;Int_03_ba_weapons_mod;Int_03_ba_bikemod"},
    {"moc", 1103.57f, -2996.5f, -40.0f, 180.f, "", ""},
    {"mansion1", 543.85f, 712.75f, 201.0f, 0.f, "m25_2_ch2_04_mansion_interior_a;m25_2_ch2_04_mansion_interior_b;m25_2_ch2_04_mansion_interior_c", MANSION_SETS},
    {"mansion2", -1630.43f, 470.85f, 128.0f, 0.f, "m25_2_ch1_06e_mansion_interior_a;m25_2_ch1_06e_mansion_interior_b;m25_2_ch1_06e_mansion_interior_c", MANSION_SETS},
    {"mansion3", -2601.71f, 1874.83f, 166.0f, 0.f, "m25_2_ch1_09_mansion_interior_a;m25_2_ch1_09_mansion_interior_b;m25_2_ch1_09_mansion_interior_c", MANSION_SETS},
    {"vehware", 994.59f, -3002.59f, -39.65f, 0.f, "imp_impexp_interior_placement_interior_1_impexp_intwaremed_milo_", "branded_style_set;car_floor_hatch"},
    {"casino", 1089.97f, 206.0f, -49.0f, 0.f, "vw_casino_main", ""},
    {"whs_s", 1088.5f, -3099.4f, -39.0f, 270.f, "ex_exec_warehouse_placement_interior_1_int_warehouse_s_dlc_milo_", ""},   // CEO warehouses
    {"whs_m", 1048.4f, -3097.1f, -39.0f, 270.f, "ex_exec_warehouse_placement_interior_0_int_warehouse_m_dlc_milo_", ""},
    {"whs_l", 993.0f, -3097.8f, -39.0f, 270.f, "ex_exec_warehouse_placement_interior_2_int_warehouse_l_dlc_milo_", ""},
    {"datacenter", DC_SPAWN[0], DC_SPAWN[1], DC_SPAWN[2], DC_SPAWN[3], DC_IPL, "dc_equipment_basic;dc_staff_basic;dc_security_basic;dc_lights_blue"},   // Mile High Data Center (IslandBuilder Annex.cs)
    {"office_mhc", MHC_OFFICE[0], MHC_OFFICE[1], MHC_OFFICE[2], MHC_OFFICE[3], MHC_OFFICE_IPL, "office_chairs;office_booze"},   // Mile High Club: our own suite MLO (IslandBuilder MhcSuite.cs)
    {"islavilla", ISLAND_VILLAINSIDE[0], ISLAND_VILLAINSIDE[1], ISLAND_VILLAINSIDE[2] - 1.0f, 0.f, "", ""},   // the island mansion (IslandBuilder)
    {"freakshop", 570.0f, -415.0f, -68.6f, 0.f, "", ""},   // Los Santos Drug Wars: xm3_dlc_int_03_xm3 (Dax's Freakshop)
    {"acidlab", 485.0f, -2625.0f, -49.0f, 270.f, "", ""},
    {"xm3_lab", 528.25f, -2637.73f, -49.0f, 270.f, "", ""},    // xm3_dlc_int_02_xm3 (origin 520,-2625,-50): the dark lab (The Last Dose finale); the floor point from the fm_content scripts
    {"xm3_clinic", 495.0f, -2566.0f, -49.0f, 270.f, "", ""},   // xm3_dlc_int_04_xm3: the white clinic (The Last Dose); floor -50.04 found with intscan (the MLO origin 495,-2560 has none)
    // Ventures.inc: the newer businesses (floors found with intscan / Online's own interior positions)
    // entity sets from am_mp_salvage_yard / am_mp_bail_office / am_mp_sb_* (the upgraded versions)
    {"salvage", 1088.0f, -2275.0f, -49.0f, 0.f, "", "set_car_lift_01_down;set_car_lift_02_down;set_mechanic_upgrade;set_safe_upgrade;set_tint_b"},   // m23_2_dlc_int_salvage
    {"bailoffice", 563.6f, -2690.1f, -49.2f, 0.f, "", "set_staff_upgrade"},   // m24_1_dlc_int_bounty: the office floor (a storeroom below at -53.8)
    {"garment", 746.0f, -993.0f, -46.0f, 0.f, "", ""},             // m24_2_int_hacker_basement (the Hacker Den)
    {"breakaway", 2.70f, -667.02f, 16.13f, 180.f, "FINBANK", ""},   // the Union Depository's vault: Project Breakaway (DarnellInc.inc)
    {"carwash", 13.5f, -1397.1f, -74.0f, 0.f, "", "set_carwash_tints"},              // m25_1_int_tycoon_car_wash
    {"weedshop", -1161.9f, -1538.6f, -49.0f, 0.f, "", "!set_heli;!set_heli_tint;set_smoke;set_smoke_tint"},   // m25_1_int_tycoon_smoke_heli: Smoke on the Water's half
    {"helitours", -1161.9f, -1538.6f, -49.0f, 0.f, "", "!set_smoke;!set_smoke_tint;set_heli;set_heli_tint"},    // the same MLO dressed as Higgins Helitours
    // Arena War (mpchristmas2018): the Arena Workshop under the Maze Bank Arena (am_mp_arena_garage's spawn) and the arena
    {"arenaws", 209.421f, 5163.441f, -88.2f, 0.f, "xs_arena_interior_mod;xs_arena_interior_mod_2", "Set_Int_MOD_SHELL_DEF;Set_Int_MOD_BOOTH_COMBO;Set_Int_MOD_CONSTRUCTION_03;Set_Int_MOD_TROPHY_CAREER;Set_Int_MOD_TROPHY_WAR"},
    {"arena", 2800.0f, -3800.0f, 101.0f, 0.f, "xs_arena_interior", ""},   // xs_x18_int_01
    {"kortz", 2603.17f, 5903.76f, -50.0f, 0.f, "",
     "set_background_art;set_exhibit_walls;set_exhibit_robbable;set_exhibit_dressing;set_alarm_panel;set_cameras_02;set_keypads_exhibit;set_glass_pane;set_tvs"},
    {"psbank", 247.0f, 222.0f, 106.3f, 160.f, "", ""},
};
struct OBuilding;
static const InteriorDef *FindInteriorOnline(const char *id);
static const InteriorDef *FindInterior(const char *id) {
    for (const InteriorDef &d : INTERIORS) if (!std::strcmp(d.id, id)) return &d;
    return FindInteriorOnline(id);
}

// Exterior map changes that GTA Online loads (bunker doors, facility hatches, auto shops, mansions...)
static const char *WORLD_IPLS =
    "gr_case0_bunkerclosed;gr_case1_bunkerclosed;gr_case2_bunkerclosed;gr_case3_bunkerclosed;gr_case4_bunkerclosed;gr_case5_bunkerclosed;"
    "gr_case6_bunkerclosed;gr_case7_bunkerclosed;gr_case9_bunkerclosed;gr_case10_bunkerclosed;gr_case11_bunkerclosed;"
    "xm_hatch_closed;xm_siloentranceclosed_x17;xm_bunkerentrance_door;xm_hatches_terrain;xm_hatches_terrain_lod;"
    "tr_tuner_shop_burton;tr_tuner_shop_mesa;tr_tuner_shop_mission;tr_tuner_shop_rancho;tr_tuner_shop_strawberry;"
    "m23_1_legacy_fixes;h4_ch2_mansion_final;"
    "apa_ch2_04_mansion_shared;apa_ch2_04_mansion_private;apa_ch2_04_mansion_furniture;apa_ch2_04_mansion_firepit;apa_ch2_04_mansion_railings_p;"
    "m25_2_east_mansion_gym;m25_2_east_dog_house;m25_2_mansion_props;hei_ch1_roads_mansion;apa_ch2_04_mansion_shared_distantlights;apa_ch2_04_mansion_shared_lodlights;"
    "hei_ch1_06e_mansion_shared;hei_ch1_06f_mansion_shared;hei_ch1_06e_mansion_private;hei_ch1_06e_mansion_furniture;hei_ch1_06e_mansion_firepit;"
    "hei_ch1_06e_mansion_railings_p;m25_2_mansion_gym;m25_2_dog_house;hei_ch1_06e_mansion_shared_distantlights;hei_ch1_06e_mansion_shared_lodlights;"
    "hei_ch1_09_mansion_shared;hei_ch1_09_mansion_private;hei_ch1_09_mansion_furniture;hei_ch1_09_mansion_firepit;hei_ch1_09_mansion_railings_p;"
    "m25_2_tongva_mansion_gym;m25_2_tongva_dog_house;hei_ch1_09_mansion_shared_distantlights;hei_ch1_09_mansion_shared_lodlights;"
    "m26_1_mp2026_01_additions_exterior;m26_1_mp2026_01_additions_exterior_cctv;"
    // the newer businesses' exteriors (Ventures.inc): salvage yard signs, bail office fronts, the garment factory door, money fronts
    "m23_2_cs1_05_reds;m23_2_cs4_11_reds;m23_2_id2_04_reds;m23_2_sc1_03_reds;m23_2_sp1_03_reds;"
    "m24_1_bailoffice_davis;m24_1_bailoffice_delperro;m24_1_bailoffice_missionrow;m24_1_bailoffice_paletobay;m24_1_bailoffice_vinewood;"
    "m24_2_garment_factory_door;m25_1_carwash;m25_1_helitours;m25_1_smokeonthewater;xs_arena_banners_ipl";

// ---------------------------------------------------------------- Properties
enum PType { T_APT, T_HOUSE, T_MANSION, T_PENTHOUSE, T_OFFICE, T_CLUB, T_METH, T_WEED, T_COKE, T_CASH, T_DOCS, T_BUNKER, T_HANGAR,
             T_FACILITY, T_NIGHTCLUB, T_ARCADE, T_AUTOSHOP, T_AGENCY, T_VEHWARE, T_KOSATKA, T_VILLA, T_GARAGE, T_DATACENTER,
             T_SALVAGE, T_BAIL, T_GARMENT, T_CARWASH, T_WEEDSHOP, T_HELITOURS, T_ARENAWS, T_WAREHOUSE, T_COUNT };
struct TypeInfo { const char *label; int blip, colour, garage; bool residence, business; };
static const TypeInfo TYPES[T_COUNT] = {
    {"Apartments", 40, 0, 10, true, false}, {"Houses", 40, 0, 10, true, false}, {"Mansions", 948, 0, 20, true, false},
    {"Casino Penthouse", 40, 0, 10, true, false}, {"Executive Offices", 475, 0, 60, false, true}, {"MC Clubhouses", 492, 0, 10, false, false},
    {"Meth Labs", 499, 0, 0, false, true}, {"Weed Farms", 496, 0, 0, false, true}, {"Cocaine Lockups", 497, 0, 0, false, true},
    {"Counterfeit Cash Factories", 500, 0, 0, false, true}, {"Document Forgery Offices", 498, 0, 0, false, true},
    {"Bunkers", 557, 0, 0, false, true}, {"Hangars", 569, 0, 0, false, true}, {"Facilities", 590, 0, 0, false, false},
    {"Nightclubs", 614, 0, 20, false, true}, {"Arcades", 740, 0, 0, false, true}, {"Auto Shops", 779, 0, 10, false, true},
    {"Agency", 826, 0, 20, false, true}, {"Vehicle Warehouses", 524, 0, 0, false, true}, {"Kosatka", 760, 0, 0, false, false},
    {"Isla Neon Villa", 40, 0, 8, true, false}, {"Garages", 357, 0, 10, false, false},
    {"Data Centers", 521, 0, 15, false, true},
    {"Salvage Yards", 867, 0, 10, false, true}, {"Bail Offices", 893, 0, 0, false, true}, {"Garment Factory", 900, 0, 0, false, true},
    {"Hands On Car Wash", 931, 0, 0, false, true}, {"Smoke on the Water", 925, 0, 0, false, true}, {"Higgins Helitours", 928, 0, 0, false, true},
    {"Arena Workshop", 643, 0, 0, false, false},
    {"Special Cargo Warehouses", 473, 0, 0, false, true},   // bought on the SecuroServ computer (BizApps.inc), like GTA Online
};
// ob: index in O_BUILDINGS (GTA Online building: exact entrances/exits), -1 = Gori Online's own placement.
// cars: garage size (0 = the type's default).
struct PropDef { const char *name; uint8_t type; int price; float x, y, z, h; const char *interior; int ob = -1; int cars = 0; };
#include "online_props.h"
#include "NewApartments.inc"   // new apartments in empty buildings (IslandBuilder Apartments.cs)
// Gori Online's own properties (businesses, bunkers, mansions...). Apartments, houses, garages,
// offices and MC clubhouses come from GTA Online's data (online_props.h).
static const PropDef PROPS_GORI[] = {
    {"The Vinewood Residence", T_MANSION, 11500000, 543.85f, 712.75f, 201.0f, 0.f, "mansion1"},
    {"Richman Villa", T_MANSION, 12800000, -1630.43f, 470.85f, 128.0f, 0.f, "mansion2"},
    {"The Tongva Estate", T_MANSION, 11800000, -2601.71f, 1874.83f, 166.0f, 0.f, "mansion3"},
    {"Diamond Casino Penthouse", T_PENTHOUSE, 1500000, 924.4f, 46.9f, 81.1f, 60.f, "penthouse"},
    // GTA Online's 22 Special Cargo warehouses (appsecuroserv.ysc: positions, sizes; prices: GTA Online)
    {"Pacific Bait Storage", T_WAREHOUSE, 376000, 50.92f, -2560.01f, 6.00f, 0.f, "whs_s"},
    {"White Widow Garage", T_WAREHOUSE, 360000, -1074.85f, -1257.45f, 5.69f, 0.f, "whs_s"},
    {"Celltowa Unit", T_WAREHOUSE, 318000, 901.94f, -1019.43f, 34.97f, 0.f, "whs_s"},
    {"Convenience Store Lockup", T_WAREHOUSE, 250000, 253.90f, -1955.93f, 22.95f, 0.f, "whs_s"},
    {"Foreclosed Garage", T_WAREHOUSE, 400000, -426.28f, 180.90f, 80.69f, 0.f, "whs_s"},
    {"Xero Gas Factory", T_WAREHOUSE, 2365000, -1050.36f, -2023.94f, 12.16f, 0.f, "whs_l"},
    {"Derriere Lingerie Backlot", T_WAREHOUSE, 902000, -1275.38f, -815.43f, 17.11f, 0.f, "whs_m"},
    {"Bilgeco Warehouse", T_WAREHOUSE, 2825000, -883.29f, -2730.54f, 12.83f, 0.f, "whs_l"},
    {"Pier 400 Utility Building", T_WAREHOUSE, 392000, 269.68f, -3016.28f, 5.72f, 0.f, "whs_s"},
    {"GEE Warehouse", T_WAREHOUSE, 880000, 1561.40f, -2138.70f, 77.53f, 0.f, "whs_m"},
    {"LS Marine Building 3", T_WAREHOUSE, 994000, -303.79f, -2698.39f, 6.00f, 0.f, "whs_m"},
    {"Railyard Warehouse", T_WAREHOUSE, 1017000, 507.21f, -649.59f, 24.75f, 0.f, "whs_m"},
    {"Fridgit Annexe", T_WAREHOUSE, 925000, -525.82f, -1775.87f, 21.35f, 0.f, "whs_m"},
    {"Disused Factory Outlet", T_WAREHOUSE, 971000, -291.64f, -1352.56f, 31.31f, 0.f, "whs_m"},
    {"Discount Retail Unit", T_WAREHOUSE, 948000, 348.64f, 324.43f, 104.32f, 0.f, "whs_m"},
    {"Logistics Depot", T_WAREHOUSE, 2600000, 922.08f, -1561.30f, 29.75f, 0.f, "whs_l"},
    {"Darnell Bros Warehouse", T_WAREHOUSE, 3500000, 763.74f, -885.21f, 25.09f, 0.f, "whs_l"},
    {"Wholesale Furniture", T_WAREHOUSE, 1900000, 1043.88f, -2172.60f, 30.47f, 0.f, "whs_l"},
    {"Cypress Warehouses", T_WAREHOUSE, 3265000, 1001.66f, -2511.88f, 28.30f, 0.f, "whs_l"},
    {"West Vinewood Backlot", T_WAREHOUSE, 2135000, -263.14f, 194.34f, 85.18f, 0.f, "whs_l"},
    {"Old Power Station", T_WAREHOUSE, 1000000, 547.81f, -1942.51f, 23.99f, 0.f, "whs_m"},
    {"Walker & Sons Warehouse", T_WAREHOUSE, 3040000, 88.97f, -2216.88f, 6.06f, 0.f, "whs_l"},
    {"Mile High Data Center", T_DATACENTER, 3450000, DC_ENTRANCE[0], DC_ENTRANCE[1], DC_ENTRANCE[2], DC_ENTRANCE[3], "datacenter"},   // the MHC annex (IslandBuilder Annex.cs)
    {"Mile High Club Office", T_OFFICE, 5650000, MHC_ENTRANCE[0], MHC_ENTRANCE[1], MHC_ENTRANCE[2], MHC_ENTRANCE[3], "office_mhc"},
    {"Meth Lab: Paleto Bay", T_METH, 910000, 51.6f, 6486.0f, 31.4f, 315.f, "meth"},
    {"Weed Farm: Mount Chiliad", T_WEED, 715000, 416.5f, 6520.4f, 27.7f, 270.f, "weed"},
    {"Cocaine Lockup: Elysian Island", T_COKE, 1500000, -253.6f, -2591.0f, 6.0f, 90.f, "coke"},
    {"Counterfeit Cash Factory: Cypress Flats", T_CASH, 1015000, 671.2f, -2667.6f, 6.1f, 90.f, "cash"},
    {"Document Forgery: Grand Senora", T_DOCS, 735000, 379.6f, 3584.5f, 33.3f, 80.f, "docs"},
    {"Bunker: Chumash", T_BUNKER, 2375000, -3180.466f, 1374.192f, 19.96f, 0.f, "bunker"},
    {"Bunker: Paleto Forest", T_BUNKER, 1650000, -783.0755f, 5934.686f, 24.31f, 0.f, "bunker"},
    {"Bunker: Raton Canyon", T_BUNKER, 1550000, -391.3216f, 4363.728f, 58.66f, 0.f, "bunker"},
    {"Bunker: Grand Senora Oilfields", T_BUNKER, 1500000, 481.0465f, 2995.135f, 43.97f, 0.f, "bunker"},
    {"Bunker: Route 68", T_BUNKER, 1475000, 24.43542f, 2959.705f, 58.36f, 0.f, "bunker"},
    {"Bunker: Grand Senora Desert", T_BUNKER, 1165000, 848.6175f, 2996.567f, 45.82f, 0.f, "bunker"},
    {"Bunker: Smoke Tree Road", T_BUNKER, 1375000, 2126.785f, 3335.04f, 48.21f, 0.f, "bunker"},
    {"Bunker: Thomson Scrapyard", T_BUNKER, 1450000, 2493.654f, 3140.399f, 51.29f, 0.f, "bunker"},
    {"Bunker: Farmhouse", T_BUNKER, 1650000, 1570.372f, 2254.549f, 78.89f, 0.f, "bunker"},
    {"Bunker: Grapeseed", T_BUNKER, 1700000, 1823.961f, 4708.14f, 42.50f, 0.f, "bunker"},
    {"Bunker: Lago Zancudo", T_BUNKER, 1750000, -3058.714f, 3329.19f, 12.58f, 0.f, "bunker"},
    {"Hangar: LSIA A17", T_HANGAR, 1200000, -1148.3f, -3406.4f, 13.9f, 330.f, "hangar"},
    {"Hangar: Fort Zancudo A2", T_HANGAR, 3250000, -2022.6f, 3154.1f, 32.8f, 240.f, "hangar"},
    {"Facility: Grand Senora Desert", T_FACILITY, 1749600, 1286.924f, 2846.06f, 49.39f, 0.f, "facility"},
    {"Facility: Route 68", T_FACILITY, 1813500, 18.633f, 2610.834f, 86.0f, 0.f, "facility"},
    {"Facility: Sandy Shores", T_FACILITY, 1960000, 2768.574f, 3919.924f, 45.82f, 0.f, "facility"},
    {"Facility: Mount Gordo", T_FACILITY, 2165000, 3406.90f, 5504.77f, 26.28f, 0.f, "facility"},
    {"Facility: Paleto Bay", T_FACILITY, 2287500, 1.90f, 6832.18f, 15.82f, 0.f, "facility"},
    {"Facility: Lago Zancudo", T_FACILITY, 2595000, -2231.53f, 2418.42f, 12.18f, 0.f, "facility"},
    {"Facility: Zancudo River", T_FACILITY, 2970000, -6.92f, 3327.0f, 41.63f, 0.f, "facility"},
    {"Facility: Ron Alternates Wind Farm", T_FACILITY, 2285000, 2073.62f, 1748.77f, 104.51f, 0.f, "facility"},
    {"Facility: Land Act Reservoir", T_FACILITY, 2450000, 1874.35f, 284.34f, 164.31f, 0.f, "facility"},
    {"Nightclub: La Mesa", T_NIGHTCLUB, 1500000, 760.0f, -1337.0f, 27.0f, 0.f, "nightclub"},
    {"Nightclub: Mission Row", T_NIGHTCLUB, 1600000, 348.0f, -979.0f, 30.0f, 0.f, "nightclub"},
    {"Nightclub: Strawberry", T_NIGHTCLUB, 1525000, -118.0f, -1260.0f, 30.0f, 0.f, "nightclub"},
    {"Nightclub: West Vinewood", T_NIGHTCLUB, 1700000, 9.0f, 221.0f, 109.0f, 0.f, "nightclub"},
    {"Nightclub: Cypress Flats", T_NIGHTCLUB, 1080000, 868.0f, -2098.0f, 31.0f, 0.f, "nightclub"},
    {"Nightclub: Del Perro", T_NIGHTCLUB, 1395000, -1287.0f, -647.0f, 27.0f, 0.f, "nightclub"},
    {"Nightclub: LSIA", T_NIGHTCLUB, 1135000, -680.0f, -2461.0f, 14.0f, 0.f, "nightclub"},
    {"Nightclub: Elysian Island", T_NIGHTCLUB, 1045000, 192.0f, -3168.0f, 6.0f, 0.f, "nightclub"},
    {"Nightclub: Downtown Vinewood", T_NIGHTCLUB, 1670000, 373.0f, 254.0f, 103.0f, 0.f, "nightclub"},
    {"Nightclub: Vespucci Canals", T_NIGHTCLUB, 1200000, -1171.0f, -1150.0f, 6.0f, 0.f, "nightclub"},
    {"Arcade: Pixel Pete's (Paleto Bay)", T_ARCADE, 1235000, -245.8f, 6212.6f, 31.5f, 45.f, "arcade"},
    {"Arcade: Videogeddon (La Mesa)", T_ARCADE, 1500000, 758.7f, -816.0f, 26.3f, 90.f, "arcade"},
    {"Auto Shop: La Mesa", T_AUTOSHOP, 1830000, 888.0f, -890.0f, 26.0f, 90.f, "autoshop"},
    {"Auto Shop: Strawberry", T_AUTOSHOP, 1670000, -66.0f, -1307.0f, 29.2f, 180.f, "autoshop"},
    {"Agency: Rockford Hills", T_AGENCY, 2830000, -1012.0f, -414.0f, 39.6f, 210.f, "agency"},
    // The Chop Shop / Bottom Dollar Bounties / Agents of Sabotage / Money Fronts (Ventures.inc): freemode.ysc's entrance locates
    {"Salvage Yard: Paleto Bay", T_SALVAGE, 1640000, -190.38f, 6268.67f, 31.49f, 131.3f, "salvage"},
    {"Salvage Yard: Sandy Shores", T_SALVAGE, 1750000, 2514.51f, 4110.80f, 38.61f, 154.3f, "salvage"},
    {"Salvage Yard: La Puerta", T_SALVAGE, 2375000, -510.21f, -1741.12f, 19.35f, 55.0f, "salvage"},
    {"Salvage Yard: Strawberry", T_SALVAGE, 2000000, -11.71f, -1311.69f, 29.30f, 90.0f, "salvage"},
    {"Salvage Yard: Murrieta Heights", T_SALVAGE, 2140000, 1191.19f, -1264.92f, 35.33f, 355.1f, "salvage"},
    {"Bail Office: Mission Row", T_BAIL, 1700000, 489.3f, -932.6f, 26.8f, 90.f, "bailoffice"},
    {"Bail Office: West Vinewood", T_BAIL, 1700000, 81.4f, 20.8f, 69.1f, 160.f, "bailoffice"},
    {"Bail Office: Del Perro", T_BAIL, 1750000, -1417.1f, -658.4f, 28.7f, 30.f, "bailoffice"},
    {"Bail Office: Davis", T_BAIL, 1600000, 137.3f, -1696.0f, 29.3f, 140.f, "bailoffice"},
    {"Bail Office: Paleto Bay", T_BAIL, 1550000, -58.6f, 6502.3f, 31.6f, 225.f, "bailoffice"},
    {"Garment Factory: La Mesa", T_GARMENT, 1950000, 716.8f, -962.0f, 30.4f, 180.f, "garment"},
    {"Hands On Car Wash: Strawberry", T_CARWASH, 1400000, 25.6f, -1409.1f, 29.8f, 270.f, "carwash"},
    {"Smoke on the Water: Vespucci", T_WEEDSHOP, 715000, -1163.7f, -1566.5f, 4.95f, 35.f, "weedshop"},
    {"Higgins Helitours: Vespucci Heliport", T_HELITOURS, 2050000, -758.7f, -1515.3f, 5.36f, 110.f, "helitours"},
    {"Arena Workshop: Maze Bank Arena", T_ARENAWS, 1595000, -366.75f, -1864.03f, 19.53f, 160.f, "arenaws"},   // ArenaWar.inc / ModShop.inc
    {"Vehicle Warehouse: La Mesa", T_VEHWARE, 1500000, 812.5f, -2380.0f, 29.6f, 270.f, "vehware"},
    {"Kosatka", T_KOSATKA, 2200000, 0.f, 0.f, 0.f, 0.f, "kosatka"},
    {"Isla Neon Villa", T_VILLA, 0, ISLAND_VILLADOOR[0], ISLAND_VILLADOOR[1], ISLAND_VILLADOOR[2], ISLAND_VILLADOOR[3], "islavilla"},
};
static std::vector<PropDef> PROPS;
static int NPROPS = 0;
// The map pack (Isla Neon, Hawick Gardens, the Mile High Club and our flats: dlcpacks/islaneon) is not part of the public download.
// Without it nothing of ours that stands in it may show: no island on the radar, no doors to buildings that are not there.
static bool MapPack() {
    static int has = -1;   // tests: -DNO_MAP_PACK builds the plugin as if it were missing
#ifdef NO_MAP_PACK
    return false;
#endif
    if (has < 0) has = NB(N<int>(N_IS_MODEL_IN_CDIMAGE, Joaat("islaneon_ter_3_3_land"))) ? 1 : 0;
    return has == 1;
}
static void BuildProps() {
    if (NPROPS) return;
    for (int i = 0; i < NO_PROPS; ++i) PROPS.push_back(O_PROPS[i]);
    for (const PropDef &p : PROPS_GORI) if (MapPack() || (p.type != T_VILLA && p.type != T_DATACENTER && std::strcmp(p.name, "Mile High Club Office"))) PROPS.push_back(p);
    if (MapPack()) NaptAddProps(PROPS);
    NPROPS = (int)PROPS.size();
}
static const OBuilding *BuildingOf(int i) { return i >= 0 && i < NPROPS && PROPS[i].ob >= 0 ? BldAt(PROPS[i].ob) : nullptr; }
// first entrance of a kind (1 walk-in, 2 garage) of an Online building
static const OEntrance *EntranceOf(const OBuilding *b, int kind) {
    if (b) for (int k = 0; k < b->ne; ++k) if (b->e[k].kind == kind) return &b->e[k];
    return nullptr;
}
static const InteriorDef *FindInteriorOnline(const char *id) {
    for (const InteriorDef &d : O_INTERIORS) if (!std::strcmp(d.id, id)) return &d;
    return FindInteriorNapt(id);
}
static int FindProp(const std::string &name) { for (int i = 0; i < NPROPS; ++i) if (name == PROPS[i].name) return i; return -1; }

// ---------------------------------------------------------------- State + saving
// Vehicles you own. prop = the property garage it lives in ("" = mechanic storage, "@air" hangar, "@sea" marina)
struct GVeh { std::string prop, model, plate, data; };
static std::vector<GVeh> g_garage;
static std::vector<std::string> g_props;       // owned property names
static std::string g_spawnProp;
static int g_armors[5] = {0};   // body armor carried
static int g_rp = 0, g_snacks[3] = {5, 2, 1}, g_char = 1, g_playMin = 0, g_heistReadyAt = 0;
static bool g_starter = false, g_optMpMap = true, g_optIsland = true;
static int g_hideJobs = 0;   // Map Blip Options > Jobs: bit 0 races, 1 survivals, 2 deathmatches hidden on the map
struct BizState { std::string prop; float supplies = 0.f, stock = 0.f; int safe = 0; };
static std::vector<BizState> g_biz;
static const int NHEISTS = 8;
static int g_heistStage[NHEISTS] = {0};
static int g_heistCut[NHEISTS] = {25, 25, 25, 25, 25, 25, 25, 25};
static bool g_ctlBusy = false;   // Controls.inc
static int g_noPauseUntil = 0;   // Esc closed a screen of ours: it would open the pause menu as it's let go
static int g_heistCutsX = 0;   // the setups' end scenes you have watched: bit (heist * 6 + stage), HeistCuts.inc
static int g_heistCuts = 0;   // Online's heist scenes you have watched: bit (heist * 3 + which), HeistCuts.inc
static struct { int first = 0, next = 0; bool broken = false, dead = false, crewBroken = false, crewSet = false; std::string crew; } g_ha;   // the heists' one-time bonuses: finales passed before, the next in Online's order, what's been lost
static int g_lastHeistPay = -1;   // the leader's cut of the finale just passed (its results show it, not the whole take)   // the crew's cut of each heist's finale, % per member (its lobby)
// Island colours (logical colour -> stunt prop tint index), tunable in GoriOnline.ini ("tints=")
static int g_bestTrial = 0;   // Isla Neon time trial record (ms)
static int g_chips = 0;       // Diamond Casino chips
static long long g_bonusNext = 0;   // the cashier's daily chips (unix time)
static long long g_wheelNext = 0;   // Lucky Wheel: next spin allowed (unix time)
static std::map<std::string, int> g_cust;
static std::string g_yachtName;   // the Super Yacht's name (Docktease)   // property upgrades: "Property|Category" -> option
static std::vector<std::string> g_unsets;   // entity sets LoadInterior switches off (the alternatives of an upgrade)

static bool Owns(const std::string &name) { for (auto &o : g_props) if (o == name) return true; return false; }
static BizState *BizOf(const std::string &prop) { for (auto &b : g_biz) if (b.prop == prop) return &b; return nullptr; }

// Two profiles: the story characters share GoriOnline.ini; GTA Local Online's freemode "YOU"
// character has its own (properties, businesses, heists, RP...), kept in its server profile through
// LocalOnline.asi (LocalOnline_GetData/SetData, key "gorionline"). g_profileYou = which one is loaded.
static bool g_profileYou = false;
static bool YouActive();
static bool YouSetData(const std::string &text);
static bool YouGetData(std::string &text);
static std::string g_outfit[6];   // the wardrobe's saved outfits (AptActs.inc)
static void BtSave(std::string &out);   // Boutiques.inc: what you bought
static void BtLoad(const std::string &v);
static std::string g_wornSaved;   // the clothes bought as they were last sent to the server
static std::vector<std::string> g_recentJobs;   // the keys of the last jobs played, the newest first (the pause menu's Recently Played Jobs)
static std::string g_orgCeoName, g_orgMcName;   // the names of your organisation and your club (Org.inc)
static std::string Serialize() {
    std::string out;
    char b[512];
    std::snprintf(b, sizeof b, "rp=%d\nsnacks=%d,%d,%d\nchar=%d\nstarter=%d\nspawn=%s\nplaymin=%d\nheistcd=%d\nmpmap=%d\nisland=%d\nbesttrial=%d\n",
                  g_rp, g_snacks[0], g_snacks[1], g_snacks[2], g_char, g_starter ? 1 : 0, g_spawnProp.c_str(), g_playMin, g_heistReadyAt,
                  g_optMpMap ? 1 : 0, g_optIsland ? 1 : 0, g_bestTrial);
    out += b;
    std::snprintf(b, sizeof b, "chips=%d\nwheelnext=%lld\nbonusnext=%lld\n", g_chips, g_wheelNext, g_bonusNext);
    out += b;
    if (!g_orgCeoName.empty()) out += "orgname=" + g_orgCeoName + "\n";
    if (!g_orgMcName.empty()) out += "mcname=" + g_orgMcName + "\n";
    if (!g_yachtName.empty()) out += "yachtname=" + g_yachtName + "\n";
    for (auto &c : g_cust) out += "cust=" + c.first + "|" + std::to_string(c.second) + "\n";
    for (int i = 0; i < NHEISTS; ++i) if (g_heistStage[i]) out += "heist=" + std::to_string(i) + "|" + std::to_string(g_heistStage[i]) + "\n";
    if (!g_profileYou) BtSave(out);   // on the server it has a key of its own (YouSetData): the value of one key ends at 24 KB
    { char b[80]; std::snprintf(b, sizeof b, "armors=%d,%d,%d,%d,%d\n", g_armors[0], g_armors[1], g_armors[2], g_armors[3], g_armors[4]); out += b; }
    if (!g_recentJobs.empty()) { out += "recent="; for (auto &k : g_recentJobs) out += k + ";"; out += "\n"; }
    if (g_hideJobs) out += "hidejobs=" + std::to_string(g_hideJobs) + "\n";
    if (g_heistCuts) out += "heistcuts=" + std::to_string(g_heistCuts) + "\n";
    if (g_heistCutsX) out += "heistcutsx=" + std::to_string(g_heistCutsX) + "\n";
    if (g_ha.first || g_ha.next || g_ha.broken || g_ha.dead || g_ha.crewBroken || g_ha.crewSet)
        out += "heistaward=" + std::to_string(g_ha.first) + "|" + std::to_string(g_ha.next) + "|" + std::to_string((int)g_ha.broken) + "|" + std::to_string((int)g_ha.dead) + "|" + std::to_string((int)g_ha.crewBroken) + "|" + std::to_string((int)g_ha.crewSet) + "|" + g_ha.crew + "\n";
    for (auto &p : g_props) out += "prop=" + p + "\n";
    for (auto &z : g_biz) { std::snprintf(b, sizeof b, "biz=%s|%.2f|%.2f|%d\n", z.prop.c_str(), z.supplies, z.stock, z.safe); out += b; }
    for (auto &c : g_garage) out += "veh=" + c.prop + "|" + c.model + "|" + c.plate + "|" + c.data + "\n";
    for (int i = 0; i < 6; ++i) if (!g_outfit[i].empty()) out += "outfit=" + std::to_string(i) + "|" + g_outfit[i] + "\n";
    return out;
}
static void Save() {
    std::string text = Serialize();
    if (g_profileYou) { if (YouActive()) YouSetData(text); return; }   // never written into the story .ini
    FILE *f = std::fopen(g_iniPath.c_str(), "w");
    if (!f) return;
    std::fwrite(text.data(), 1, text.size(), f);
    std::fclose(f);
}
static std::string Renamed(const std::string &old) {     // names used by the first version of the mod
    static const char *map[][2] = {{"Eclipse Towers", "Eclipse Towers, Apt 3"}, {"Del Perro Heights", "Del Perro Heights, Apt 4"},
        {"Richards Majestic", "Richards Majestic, Apt 2"}, {"4 Integrity Way", "4 Integrity Way, Apt 28"}, {"Tinsel Towers", "Tinsel Towers, Apt 42"},
        // v8: GTA Online's own names and buildings
        {"0115 Bay City Ave", "0115 Bay City Ave, Apt 45"}, {"2677 Whispymound Drive", "3677 Whispymound Drive"},
        {"2133 Mad Wayne Thunder Drive", "2113 Mad Wayne Thunder Drive"}, {"Clubhouse: Paleto Bay", "Paleto Bay Northeast Clubhouse"},
        {"Clubhouse: Sandy Shores", "Sandy Shores Clubhouse"}, {"Clubhouse: East Vinewood", "Downtown Vinewood Clubhouse"}};
    for (auto &m : map) if (old == m[0]) return m[1];
    return old;
}
static void LoadText(const std::string &text) {
    size_t at = 0;
    while (at < text.size()) {
        size_t nl = text.find('\n', at);
        std::string s = text.substr(at, nl == std::string::npos ? std::string::npos : nl - at);
        at = nl == std::string::npos ? text.size() : nl + 1;
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
        size_t eq = s.find('=');
        if (eq == std::string::npos) continue;
        std::string k = s.substr(0, eq), v = s.substr(eq + 1);
        if (k == "worn") BtLoad(v);
        if (k == "recent") { g_recentJobs = Split(v, ';'); g_recentJobs.erase(std::remove(g_recentJobs.begin(), g_recentJobs.end(), std::string()), g_recentJobs.end()); }
        if (k == "orgname") g_orgCeoName = v;
        if (k == "mcname") g_orgMcName = v;
        if (k == "rp") g_rp = std::atoi(v.c_str());
        else if (k == "armors") { auto p = Split(v, ','); for (int i = 0; i < 5 && i < (int)p.size(); ++i) g_armors[i] = std::max(0, std::min(10, std::atoi(p[i].c_str()))); }
        else if (k == "snacks") { auto p = Split(v, ','); for (int i = 0; i < 3 && i < (int)p.size(); ++i) g_snacks[i] = std::atoi(p[i].c_str()); }
        else if (k == "char") g_char = std::atoi(v.c_str());
        else if (k == "starter") g_starter = v == "1";
        else if (k == "spawn") g_spawnProp = Renamed(v);
        else if (k == "playmin") g_playMin = std::atoi(v.c_str());
        else if (k == "heistcd") g_heistReadyAt = std::atoi(v.c_str());
        else if (k == "mpmap") g_optMpMap = v != "0";
        else if (k == "island") g_optIsland = v != "0";
        else if (k == "hidejobs") g_hideJobs = std::atoi(v.c_str()) & 7;
        else if (k == "besttrial") g_bestTrial = std::atoi(v.c_str());
        else if (k == "chips") g_chips = std::atoi(v.c_str());
        else if (k == "cust") {
            size_t q = v.rfind('|'), c = v.find('|');
            if (q != std::string::npos) g_cust[Renamed(v.substr(0, c)) + v.substr(c, q - c)] = std::atoi(v.c_str() + q + 1);
        }
        else if (k == "bonusnext") g_bonusNext = std::atoll(v.c_str());
        else if (k == "wheelnext") g_wheelNext = std::atoll(v.c_str());
        else if (k == "yachtname") g_yachtName = v;
        else if (k == "outfit") { size_t b = v.find('|'); int i = std::atoi(v.c_str()); if (b != std::string::npos && i >= 0 && i < 6) g_outfit[i] = v.substr(b + 1); }
        else if (k == "heistcuts") g_heistCuts = std::atoi(v.c_str());
        else if (k == "heistcutsx") g_heistCutsX = std::atoi(v.c_str());
        else if (k == "heistaward") { auto p = Split(v, '|'); if (p.size() > 5) { g_ha.first = std::atoi(p[0].c_str()); g_ha.next = std::atoi(p[1].c_str()); g_ha.broken = p[2] == "1"; g_ha.dead = p[3] == "1"; g_ha.crewBroken = p[4] == "1"; g_ha.crewSet = p[5] == "1"; g_ha.crew = p.size() > 6 ? p[6] : ""; } }
        else if (k == "heist") { auto p = Split(v, '|'); int i = std::atoi(p[0].c_str()); if (i >= 0 && i < NHEISTS && p.size() > 1) g_heistStage[i] = std::atoi(p[1].c_str()); }
        else if (k == "prop") { std::string n = Renamed(v); if ((FindProp(n) >= 0 || !MapPack()) && !Owns(n)) g_props.push_back(n); }   // without the map pack its properties are kept in the save, just not shown
        else if (k == "biz") {
            auto p = Split(v, '|');
            if (p.size() < 4 || BizOf(p[0])) continue;
            BizState b; b.prop = Renamed(p[0]); b.supplies = (float)std::atof(p[1].c_str()); b.stock = (float)std::atof(p[2].c_str()); b.safe = std::atoi(p[3].c_str());
            g_biz.push_back(b);
        }
        else if (k == "veh") {
            auto p = Split(v, '|');
            if (p.size() < 4) continue;
            GVeh g; g.prop = Renamed(p[0]); g.model = p[1]; g.plate = p[2]; g.data = p[3];
            g_garage.push_back(g);
        }
        else if (k == "car") {    // first versions: model|primary|secondary|plate|mods
            auto p = Split(v, '|');
            GVeh g; g.prop = "?"; g.model = p[0];
            g.plate = p.size() > 3 ? p[3] : "GORI";
            while (!g.plate.empty() && g.plate.back() == ' ') g.plate.pop_back();
            while (!g.plate.empty() && g.plate.front() == ' ') g.plate.erase(g.plate.begin());
            if (p.size() > 2 && !p[1].empty() && p[1] != "-1") g.data = "c=" + p[1] + "," + p[2];
            if (p.size() > 4 && !p[4].empty()) g.data += (g.data.empty() ? "" : ";") + std::string("m=") + p[4];
            g_garage.push_back(g);
        }
    }
}
static void Load() {
    std::string text;
    if (g_profileYou) { YouGetData(text); LoadText(text); return; }
    FILE *f = std::fopen(g_iniPath.c_str(), "rb");
    if (!f) return;
    char buf[4096];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) text.append(buf, n);
    std::fclose(f);
    LoadText(text);
}
// Everything a profile holds, back to a brand-new player (the display options are not per profile).
static void ResetState() {
    g_garage.clear(); g_props.clear(); g_spawnProp.clear(); g_biz.clear(); g_cust.clear(); g_unsets.clear(); g_yachtName.clear(); g_orgCeoName.clear(); g_orgMcName.clear();
    g_rp = 0; for (int &x : g_armors) x = 0; g_snacks[0] = 5; g_snacks[1] = 2; g_snacks[2] = 1; g_playMin = 0; g_heistReadyAt = 0; g_starter = false;
    for (int i = 0; i < NHEISTS; ++i) g_heistStage[i] = 0;
    g_bestTrial = 0; g_chips = 0; g_wheelNext = g_bonusNext = 0;
    for (auto &o : g_outfit) o.clear();
    BtLoad(""); g_wornSaved = "?";   // another character: sent again with the next save
    g_recentJobs.clear();
}

// Cash of the current story character (Michael/Franklin/Trevor), like the SP HUD shows
static void TrackCharacter() {
    uint32_t m = (uint32_t)N<int>(N_GET_ENTITY_MODEL, Me());
    int c = m == Joaat("player_zero") ? 0 : m == Joaat("player_one") ? 1 : m == Joaat("player_two") ? 2 : -1;
    if (c >= 0 && c != g_char && !g_profileYou) { g_char = c; Save(); }
}
static uint32_t CashStat() { char b[32]; std::snprintf(b, sizeof b, "SP%d_TOTAL_CASH", g_char); return Joaat(b); }
// GTA Local Online: while its freemode "YOU" character is the player, money belongs to that
// character (LocalOnline.asi keeps it), never to the story character. Resolved lazily by name.
struct LocalOnlineApi {
    void (*share)(int, bool) = nullptr;   // our own peds / cars that the others see as ambient (Isla Neón)
    bool (*isYou)() = nullptr;
    long long (*getMoney)() = nullptr;
    bool (*addMoney)(long long, const char *) = nullptr;
    long long (*getBank)() = nullptr;                              // API v2
    bool (*spend)(long long, const char *, bool) = nullptr;       // API v2
    int (*getData)(const char *, char *, int) = nullptr;           // API v3
    bool (*setData)(const char *, const char *) = nullptr;         // API v3
    bool (*changeAccount)(int, long long, const char *) = nullptr; // deposit (2, +) / withdraw (2, -)
    long long (*getWallet)() = nullptr;                            // API v2
    void (*requestLedger)() = nullptr;                             // API v4: Maze Bank transaction log
    int (*ledgerRevision)() = nullptr;
    int (*getLedger)(char *, int) = nullptr;
    bool (*jobOpen)(const char *, float, float, float, int) = nullptr;   // API v5: co-op jobs (Coop.inc)
    void (*jobUpdate)(int, int, float, float, float, const char *) = nullptr;
    void (*jobJoin)(unsigned) = nullptr;
    int (*jobRevision)() = nullptr;
    int (*getJobs)(char *, int) = nullptr;
    int (*getJobState)(char *, int) = nullptr;
    bool (*jobOpenKind)(const char *, float, float, float, int, int) = nullptr;   // API v6: races (Races.inc)
    void (*raceProgress)(int, int) = nullptr;
    int (*getRaceStandings)(char *, int) = nullptr;
    void (*setRespawnPoint)(float, float, float, float, int) = nullptr;   // API v11: a job's respawn point, YOU's respawns so far
    int (*respawnCount)() = nullptr;
    void (*setHomeRespawn)(float, float, float, float, int) = nullptr;
    int (*lastRespawnKind)() = nullptr;                                 // API v17: 0 a hospital, 1 a job's point, 2 the spawn location   // API v17: where a freemode death respawns you (inside = 1: we put you in)
    unsigned (*lastVehicleAttacker)(int) = nullptr;   // API v14: the player whose weapons last damaged the vehicle you drive
    void (*exitToStory)() = nullptr;                  // API v18: Leave GTA Online
    int (*apiVersion)() = nullptr;                    // (v15: RaceProgress finish -1 = only watching a scored event)
    int (*getPlayerPed)(unsigned) = nullptr;   // API v12: another player's puppet ped, the puppets held still for a cutscene
    void (*holdPuppets)(int) = nullptr;
    void (*setPlayerInfo)(int, int) = nullptr;                     // API v7: rank + flags (passive, in an activity), the players, the session
    int (*getPlayers)(char *, int) = nullptr;
    unsigned (*getSession)() = nullptr;
    int (*getPlayerName)(char *, int) = nullptr;
    void (*highlightPlayer)(unsigned, int) = nullptr;
    int (*infoState)() = nullptr;
    void (*setNameTags)(int) = nullptr;   // API v20: off under a full-screen page
    void (*setPlayerOrg)(unsigned, int, int, const char *) = nullptr;   // API v20: the colour of a player's organisation (Org.inc)
    bool (*publishCreation)(const char *, const char *, const char *, const char *) = nullptr;   // API v20: the Creator's jobs (JobCreator.inc)
    bool (*deleteCreation)(const char *) = nullptr;
    int (*getCreations)(char *, int) = nullptr, (*creationResult)(char *, int) = nullptr;
    int (*getLook)(char *, int) = nullptr; bool (*setLook)(const char *, bool) = nullptr;   // API v19: hair, face and tattoos (Boutiques.inc)
    bool (*adoptOutfit)() = nullptr;                               // API v8: the outfit worn now becomes the character's (AptActs.inc wardrobe)
    bool (*sendPlayerMessage)(unsigned, const char *, const char *) = nullptr;   // API v9: player messages (Buzzer.inc)
    int (*takePlayerMessages)(char *, int) = nullptr;
    void (*setWorldHold)(int) = nullptr;                           // API v10: the server's clock and weather held off (a race's own)
    int (*popMode)() = nullptr;                                    // API v16: shared NPCs (0 own world, 1 we own the job's NPCs, 2 the host's game does)
    int (*popHostiles)() = nullptr;
    int (*popKills)() = nullptr;
    bool (*popShown)(int) = nullptr;
    bool tried = false;
};
static LocalOnlineApi &LO() {
    static LocalOnlineApi api;
    if (!api.tried) {
        api.tried = true;
        if (HMODULE h = GetModuleHandleA("LocalOnline.asi")) {
            api.isYou = (bool (*)())GetProcAddress(h, "LocalOnline_IsYouActive");
            api.share = (void (*)(int, bool))GetProcAddress(h, "LocalOnline_ShareEntity");
            api.getMoney = (long long (*)())GetProcAddress(h, "LocalOnline_GetMoney");
            api.addMoney = (bool (*)(long long, const char *))GetProcAddress(h, "LocalOnline_AddMoney");
            if (!api.isYou || !api.getMoney || !api.addMoney) api.isYou = nullptr;
            api.getBank = (long long (*)())GetProcAddress(h, "LocalOnline_GetBank");
            api.spend = (bool (*)(long long, const char *, bool))GetProcAddress(h, "LocalOnline_Spend");
            api.getData = (int (*)(const char *, char *, int))GetProcAddress(h, "LocalOnline_GetData");
            api.setData = (bool (*)(const char *, const char *))GetProcAddress(h, "LocalOnline_SetData");
            api.changeAccount = (bool (*)(int, long long, const char *))GetProcAddress(h, "LocalOnline_ChangeAccount");
            api.getWallet = (long long (*)())GetProcAddress(h, "LocalOnline_GetWallet");
            api.requestLedger = (void (*)())GetProcAddress(h, "LocalOnline_RequestLedger");
            api.ledgerRevision = (int (*)())GetProcAddress(h, "LocalOnline_LedgerRevision");
            api.getLedger = (int (*)(char *, int))GetProcAddress(h, "LocalOnline_GetLedger");
            api.jobOpen = (bool (*)(const char *, float, float, float, int))GetProcAddress(h, "LocalOnline_JobOpen");
            api.jobUpdate = (void (*)(int, int, float, float, float, const char *))GetProcAddress(h, "LocalOnline_JobUpdate");
            api.jobJoin = (void (*)(unsigned))GetProcAddress(h, "LocalOnline_JobJoin");
            api.jobRevision = (int (*)())GetProcAddress(h, "LocalOnline_JobRevision");
            api.getJobs = (int (*)(char *, int))GetProcAddress(h, "LocalOnline_GetJobs");
            api.getJobState = (int (*)(char *, int))GetProcAddress(h, "LocalOnline_GetJobState");
            if (!api.jobOpen || !api.jobUpdate || !api.jobJoin || !api.jobRevision || !api.getJobs || !api.getJobState)
                api.jobOpen = nullptr, api.getJobs = nullptr, api.jobRevision = nullptr;
            api.jobOpenKind = (bool (*)(const char *, float, float, float, int, int))GetProcAddress(h, "LocalOnline_JobOpenKind");
            api.raceProgress = (void (*)(int, int))GetProcAddress(h, "LocalOnline_RaceProgress");
            api.getRaceStandings = (int (*)(char *, int))GetProcAddress(h, "LocalOnline_GetRaceStandings");
            if (!api.jobOpenKind || !api.raceProgress || !api.getRaceStandings) api.jobOpenKind = nullptr;
            api.setRespawnPoint = (void (*)(float, float, float, float, int))GetProcAddress(h, "LocalOnline_SetRespawnPoint");
            api.respawnCount = (int (*)())GetProcAddress(h, "LocalOnline_RespawnCount");
            api.setHomeRespawn = (void (*)(float, float, float, float, int))GetProcAddress(h, "LocalOnline_SetHomeRespawn");
            api.lastRespawnKind = (int (*)())GetProcAddress(h, "LocalOnline_LastRespawnKind");
            if (!api.setRespawnPoint || !api.respawnCount) api.setRespawnPoint = nullptr, api.respawnCount = nullptr;
            api.lastVehicleAttacker = (unsigned (*)(int))GetProcAddress(h, "LocalOnline_LastVehicleAttacker");
            api.exitToStory = (void (*)())GetProcAddress(h, "LocalOnline_ExitToStory");
            api.apiVersion = (int (*)())GetProcAddress(h, "LocalOnline_ApiVersion");
            api.getPlayerPed = (int (*)(unsigned))GetProcAddress(h, "LocalOnline_GetPlayerPed");
            api.holdPuppets = (void (*)(int))GetProcAddress(h, "LocalOnline_HoldPuppets");
            if (!api.getPlayerPed || !api.holdPuppets) api.getPlayerPed = nullptr, api.holdPuppets = nullptr;
            api.setPlayerInfo = (void (*)(int, int))GetProcAddress(h, "LocalOnline_SetPlayerInfo");
            api.getPlayers = (int (*)(char *, int))GetProcAddress(h, "LocalOnline_GetPlayers");
            api.getSession = (unsigned (*)())GetProcAddress(h, "LocalOnline_GetSession");
            api.getPlayerName = (int (*)(char *, int))GetProcAddress(h, "LocalOnline_GetPlayerName");
            api.highlightPlayer = (void (*)(unsigned, int))GetProcAddress(h, "LocalOnline_HighlightPlayer");
            api.infoState = (int (*)())GetProcAddress(h, "LocalOnline_InfoState");
            api.setNameTags = (void (*)(int))GetProcAddress(h, "LocalOnline_SetNameTags");
            api.setPlayerOrg = (void (*)(unsigned, int, int, const char *))GetProcAddress(h, "LocalOnline_SetPlayerOrg");
            api.publishCreation = (bool (*)(const char *, const char *, const char *, const char *))GetProcAddress(h, "LocalOnline_PublishCreation");
            api.deleteCreation = (bool (*)(const char *))GetProcAddress(h, "LocalOnline_DeleteCreation");
            api.getCreations = (int (*)(char *, int))GetProcAddress(h, "LocalOnline_GetCreations");
            api.creationResult = (int (*)(char *, int))GetProcAddress(h, "LocalOnline_CreationResult");
            if (!api.publishCreation || !api.deleteCreation || !api.getCreations || !api.creationResult) api.publishCreation = nullptr, api.getCreations = nullptr;
            api.getLook = (int (*)(char *, int))GetProcAddress(h, "LocalOnline_GetLook");
            api.setLook = (bool (*)(const char *, bool))GetProcAddress(h, "LocalOnline_SetLook");
            api.adoptOutfit = (bool (*)())GetProcAddress(h, "LocalOnline_AdoptOutfit");
            api.sendPlayerMessage = (bool (*)(unsigned, const char *, const char *))GetProcAddress(h, "LocalOnline_SendPlayerMessage");
            api.takePlayerMessages = (int (*)(char *, int))GetProcAddress(h, "LocalOnline_TakePlayerMessages");
            if (!api.sendPlayerMessage || !api.takePlayerMessages) api.sendPlayerMessage = nullptr, api.takePlayerMessages = nullptr;
            api.setWorldHold = (void (*)(int))GetProcAddress(h, "LocalOnline_SetWorldHold");
            api.popMode = (int (*)())GetProcAddress(h, "LocalOnline_PopMode");
            api.popHostiles = (int (*)())GetProcAddress(h, "LocalOnline_PopHostiles");
            api.popKills = (int (*)())GetProcAddress(h, "LocalOnline_PopKills");
            api.popShown = (bool (*)(int))GetProcAddress(h, "LocalOnline_PopShown");
            if (!api.popMode || !api.popHostiles || !api.popKills) api.popMode = nullptr;
        }
    }
    return api;
}
static bool YouActive() { return LO().isYou && LO().isYou(); }
static bool YouSetData(const std::string &text) {
    if (!LO().setData) return false;
    std::string worn; BtSave(worn);
    if (worn != g_wornSaved && LO().setData("gorionline.worn", worn.c_str())) g_wornSaved = worn;
    return LO().setData("gorionline", text.c_str());
}
static bool YouGetData(std::string &text) {
    text.clear();
    if (!LO().getData) return false;
    int n = LO().getData("gorionline", nullptr, 0);
    if (n <= 0) return false;
    std::string buf((size_t)n + 1, '\0');
    LO().getData("gorionline", &buf[0], n + 1);
    buf.resize((size_t)n);
    text = buf;
    int w = LO().getData("gorionline.worn", nullptr, 0);   // the clothes bought (older profiles have them inside the main text)
    if (w > 0) {
        std::string t((size_t)w + 1, '\0');
        LO().getData("gorionline.worn", &t[0], w + 1);
        t.resize((size_t)w);
        if (!text.empty() && text.back() != '\n') text += '\n';
        text += t;
    }
    return true;
}
// Like GTA Online: the internet and phone pay from the bank; shops take cash first, then the bank.
static bool g_payFromBank = false;
// what is being paid for, for the Maze Bank transaction log (GTA Online's MONEY_SPENT_* categories)
static const char *g_payWhat = nullptr;
struct PayWhat { const char *old; PayWhat(const char *w) : old(g_payWhat) { g_payWhat = w; } ~PayWhat() { g_payWhat = old; } };
static long long BankBalance() { return YouActive() && LO().getBank ? LO().getBank() : -1; }
static int GetCash() {
    if (YouActive()) { long long m = LO().getMoney(); return m > 2147483000LL ? 2147483000 : (int)m; }
    int v = 0; N<int>(N_STAT_GET_INT, CashStat(), &v, -1); return v;
}
static void SetCash(int v) {
    if (YouActive()) { LO().addMoney((long long)(v < 0 ? 0 : v) - LO().getMoney(), "Gori Online"); return; }
    N<int>(N_STAT_SET_INT, CashStat(), v < 0 ? 0 : v, 1);
}
static void AddCash(int v) { long long t = (long long)GetCash() + v; SetCash(t > 2147483000LL ? 2147483000 : (int)t); }
static bool Pay(int amount) {
    if (GetCash() < amount) {
        if (YouActive() && g_payFromBank) Notify("~r~Insufficient funds~s~ in your Maze Bank account. You need " + Money(amount) + ".");
        else Notify("~r~Not enough cash.~s~ You need " + Money(amount) + ".");
        Sound("ERROR", "HUD_FRONTEND_DEFAULT_SOUNDSET");
        return false;
    }
    if (YouActive() && LO().spend) {
        std::string why = std::string("Gori Online: ") + (g_payWhat ? g_payWhat : g_payFromBank ? "internet" : "shop");
        if (!LO().spend(amount, why.c_str(), g_payFromBank)) {
            Notify("~r~Payment declined.~s~"); Sound("ERROR", "HUD_FRONTEND_DEFAULT_SOUNDSET"); return false;
        }
    } else AddCash(-amount);
    Sound("PURCHASE", "HUD_LIQUOR_STORE_SOUNDSET");
    return true;
}

// ---------------------------------------------------------------- RP / rank
// GTA Online's RP table (freemode.ysc func_2211: ranks 1-99, then +28,500 + 50 per rank)
static const int ONLINE_RP[100] = {0,0,800,2100,3800,6100,9500,12500,16000,19800,24000,28500,33400,38700,44200,50200,56400,63000,69900,77100,84700,92500,100700,109200,118000,127100,136500,146200,156200,166500,177100,188000,199200,210700,222400,234500,246800,259400,272300,285500,299000,312700,326800,341000,355600,370500,385600,401000,416600,432600,448800,465200,482000,499000,516300,533800,551600,569600,588000,606500,625400,644500,683400,683400,703300,723400,743800,764500,785400,806500,827900,849600,871500,893600,916000,938700,961600,984700,1008100,1031800,1055700,1079800,1104200,1128800,1153700,1178800,1204200,1229800,1255600,1281700,1308100,1334600,1361400,1388500,1415800,1443300,1471100,1499100,1527300,1555800};
static int RpFor(int level) {
    if (level <= 1) return 0;
    if (level > 8000) level = 8000;
    if (level <= 99) return ONLINE_RP[level];
    long long n = level - 99;
    long long rp = 1555800LL + n * 28500LL + (n * (n + 1) / 2) * 50LL;
    return rp > 2000000000LL ? 2000000000 : (int)rp;
}
static int LevelOf(int rp) {
    int lo = 1, hi = 8000;
    while (lo < hi) { int mid = (lo + hi + 1) / 2; if (RpFor(mid) <= rp) lo = mid; else hi = mid - 1; }
    return lo;
}
static int g_rankShowUntil = 0, g_lastLevel = 1;
static bool g_menuOpen = false;
// GTA Online's rank bar: script HUD movie 19 (MP_RANK_BAR), driven like freemode.ysc func_15504..15508
static int g_rbFrom = -1, g_rbTo = -1, g_rbMs = 0, g_rbAskedAt = 0;
static bool RankBarReady() {
    if (NB(N<int>(N_HAS_SCALEFORM_SCRIPT_HUD_MOVIE_LOADED, 19))) return true;
    N(N_REQUEST_SCALEFORM_SCRIPT_HUD_MOVIE, 19);
    if (!g_rbAskedAt) g_rbAskedAt = Now();
    return false;
}
static void RankBarCall(const char *method, std::initializer_list<int> args) {
    N(N_BEGIN_SCALEFORM_SCRIPT_HUD_MOVIE_METHOD, 19, method);
    for (int v : args) N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, v);
    N(N_END_SCALEFORM_MOVIE_METHOD);
}
static void RankBarShow(int fromRp, int toRp, int ms) {
    if (!RankBarReady()) { g_rbFrom = fromRp; g_rbTo = toRp; g_rbMs = ms; return; }   // shown by RankTick once loaded
    g_rbFrom = g_rbTo = -1;
    RankBarCall("SET_COLOUR", {116, 123});                                           // HUD_COLOUR_FREEMODE / _DARK
    if (fromRp != toRp) RankBarCall("OVERRIDE_ANIMATION_SPEED", {2000});
    RankBarCall("OVERRIDE_ONSCREEN_DURATION", {ms});
    int l0 = LevelOf(fromRp), l1 = LevelOf(toRp);
    for (int l = l0; l <= l1 && l < l0 + 20; ++l)                                    // one segment per rank crossed, like Online
        RankBarCall("SET_RANK_SCORES", {RpFor(l), RpFor(l + 1), l == l0 ? fromRp : RpFor(l), l == l1 ? toRp : RpFor(l + 1), l, 100});
}
static int g_zWas = 0;
static void RankTick() {
    if (g_rbFrom >= 0 && RankBarReady()) RankBarShow(g_rbFrom, g_rbTo, g_rbMs);
    // Z / d-pad down (INPUT_MULTIPLAYER_INFO): the rank bar is up with the player list and the big radar (the client's hud.cpp)
    int st = LO().infoState ? LO().infoState() : 0;
    if (st && !g_zWas) RankBarShow(g_rp, g_rp, 10000);
    else if (!st && g_zWas && RankBarReady()) RankBarCall("REMOVE", {});
    g_zWas = st;
}
static bool g_jobTest = false;   // a job played from the Creator to try it: no pay, RP or records
static void GiveRP(int amount, const char *reason) {
    if (g_jobTest) return;
    int before = g_rp;
    g_rp += amount;
    g_rankShowUntil = Now() + 5000;
    RankBarShow(before, g_rp, 5000);
    int lvl = LevelOf(g_rp);
    if (lvl > g_lastLevel) { g_lastLevel = lvl; Shard("RANK UP", "You are now rank " + std::to_string(lvl), SH_RANK, 116); Sound("RANK_UP", "HUD_AWARDS"); }
    if (reason && !g_rbAskedAt) Notify("~b~+" + std::to_string(amount) + " RP~s~ " + reason);   // Online says nothing: its rank bar shows it
    Save();
}
static void DrawRank(bool force) {
    if (!force && Now() > g_rankShowUntil) return;
    if (NB(N<int>(N_HAS_SCALEFORM_SCRIPT_HUD_MOVIE_LOADED, 19)) || (g_rbAskedAt && Now() - g_rbAskedAt < 5000)) return;   // the real rank bar is shown
    int lvl = LevelOf(g_rp), from = RpFor(lvl), to = RpFor(lvl + 1);
    float frac = to > from ? (float)(g_rp - from) / (float)(to - from) : 0.f;
    Rect(0.5f, 0.04f, 0.32f, 0.012f, 0, 0, 0, 160);
    Rect(0.5f - 0.16f + 0.16f * frac, 0.04f, 0.32f * frac, 0.012f, 70, 170, 255, 230);
    Text(std::to_string(lvl), 0.325f, 0.022f, 0.55f, 7, 255, 255, 255, 255, 0);
    Text(std::to_string(lvl + 1), 0.675f, 0.022f, 0.55f, 7, 255, 255, 255, 255, 0);
    Text(std::to_string(g_rp) + " / " + std::to_string(to) + " RP", 0.5f, 0.05f, 0.3f, 0, 255, 255, 255, 255, 0);
}

// ---------------------------------------------------------------- Teleport + interiors
// the camera behind you and level, as Online leaves it after every move (a fall behind the fade tipped it over the roof)
static void CamBehind() { N(N_SET_GAMEPLAY_CAM_RELATIVE_HEADING, 0.f); N(N_SET_GAMEPLAY_CAM_RELATIVE_PITCH, 0.f, 1.f); }
static void Teleport(float x, float y, float z, float heading) {
    int me = Me();
    int mover = InAnyVehicle() ? MyVehicle() : me;
    bool sky = g_jobSky;   // in the middle of Online's job transition: the flight hides the move
    if (!sky) { N(N_DO_SCREEN_FADE_OUT, 500); Wait(600); }
    N(N_SET_ENTITY_COORDS, mover, x, y, z + 50.f, 0, 0, 0, 0);
    N(N_FREEZE_ENTITY_POSITION, mover, 1);
    N(N_REQUEST_COLLISION_AT_COORD, x, y, z);
    // the ground right under the point first: a door's own height (2026-11-23: leaving the casino the probe from 50 m up
    // found the canopy over its doors and put you on the roof); from above only when there is nothing near the point
    float gz = z;
    for (int i = 0; i < 40; ++i) {
        Wait(50);
        float low = 0.f, high = 0.f;
        if (NB(N<int>(N_GET_GROUND_Z_FOR_3D_COORD, x, y, z + 2.5f, &low, 0, 0)) && std::fabs(low - z) < 4.f) { gz = low; break; }
        if (NB(N<int>(N_GET_GROUND_Z_FOR_3D_COORD, x, y, z + 50.f, &high, 0, 0))) { gz = high; break; }   // collision is in: nothing near the point
    }
    N(N_FREEZE_ENTITY_POSITION, mover, 0);
    N(N_SET_ENTITY_COORDS, mover, x, y, gz + 0.5f, 0, 0, 0, 0);
    N(N_SET_ENTITY_HEADING, mover, heading);
    Wait(300);
    if (!sky) CamBehind();
    if (!sky) N(N_DO_SCREEN_FADE_IN, 500);
}
// GTA Online's points carry the right height (doors under canopies, garages under buildings): only
// snap to the floor right below them, never to whatever is highest above.
static void TeleportExact(float x, float y, float z, float heading) {
    int me = Me();
    int mover = InAnyVehicle() ? MyVehicle() : me;
    N(N_DO_SCREEN_FADE_OUT, 500);
    Wait(600);
    N(N_SET_ENTITY_COORDS, mover, x, y, z + 1.0f, 0, 0, 0, 0);
    N(N_FREEZE_ENTITY_POSITION, mover, 1);
    N(N_REQUEST_COLLISION_AT_COORD, x, y, z);
    for (int i = 0; i < 40 && !NB(N<int>(N_HAS_COLLISION_LOADED_AROUND_ENTITY, mover)); ++i) Wait(50);
    float gz = 0.f;
    if (!NB(N<int>(N_GET_GROUND_Z_FOR_3D_COORD, x, y, z + 1.5f, &gz, 0, 0)) || std::fabs(gz - z) > 2.f) gz = z;
    N(N_SET_ENTITY_COORDS, mover, x, y, gz + 0.5f, 0, 0, 0, 0);
    N(N_SET_ENTITY_HEADING, mover, heading);
    N(N_FREEZE_ENTITY_POSITION, mover, 0);
    Wait(300);
    CamBehind();
    N(N_DO_SCREEN_FADE_IN, 500);
}
static int LoadInterior(const InteriorDef &d) {
    if (!std::strcmp(d.id, "islavilla")) { g_unsets.clear(); return 0; }   // the island mansion is our own geometry, not an MLO
    for (auto &ipl : Split(d.ipls, ';')) if (!ipl.empty() && !NB(N<int>(N_IS_IPL_ACTIVE, ipl.c_str()))) N(N_REQUEST_IPL, ipl.c_str());
    int id = 0;
    for (int i = 0; i < 160; ++i) {   // up to 8 s: streaming in from across the map
        id = N<int>(N_GET_INTERIOR_AT_COORDS, d.x, d.y, d.z);
        if (id && NB(N<int>(N_IS_VALID_INTERIOR, id))) break;
        id = 0; Wait(50);
    }
    if (!id) { Log("interior %s: not found at %.1f %.1f %.1f", d.id, d.x, d.y, d.z); return 0; }
    N(N_PIN_INTERIOR_IN_MEMORY, id);
    for (auto &u : g_unsets) if (NB(N<int>(N_IS_INTERIOR_ENTITY_SET_ACTIVE, id, u.c_str()))) N(N_DEACTIVATE_INTERIOR_ENTITY_SET, id, u.c_str());
    g_unsets.clear();
    for (auto &s : Split(d.sets, ';')) {
        if (s.empty()) continue;
        if (s[0] == '!') {   // "!name": off here (MLOs dressed as two businesses)
            if (NB(N<int>(N_IS_INTERIOR_ENTITY_SET_ACTIVE, id, s.c_str() + 1))) N(N_DEACTIVATE_INTERIOR_ENTITY_SET, id, s.c_str() + 1);
            continue;
        }
        auto p = Split(s, ':');
        if (!NB(N<int>(N_IS_INTERIOR_ENTITY_SET_ACTIVE, id, p[0].c_str()))) N(N_ACTIVATE_INTERIOR_ENTITY_SET, id, p[0].c_str());
        if (p.size() > 1) N(N_SET_INTERIOR_ENTITY_SET_TINT_INDEX, id, p[0].c_str(), std::atoi(p[1].c_str()));
    }
    N(N_REFRESH_INTERIOR, id);
    return id;
}
// Our own interiors: every room is one model (walls, floor, ceiling: <name>_1, _2...). The game calls the interior ready with only
// the furniture in, and the rooms showed up seconds later: ask for them and keep the screen black until they are in (6 s at most).
static void WaitRooms(const InteriorDef &d) {
    std::string ipl = d.ipls, id = d.id, base;
    if (id.compare(0, 5, "napt_") == 0) { if (const NewAptPlace *p = NaptPlace(id.c_str() + 5)) if (p->own) base = std::string("islaneon_") + p->kind; }
    else if (size_t q = ipl.find("islaneon_mhc_office_"); q != std::string::npos) base = "islaneon_mhcs_" + ipl.substr(q + 20, 3);
    else if (ipl.find("islaneon_dc_datacenter") != std::string::npos) base = "islaneon_dc";
    if (base.empty()) return;
    std::vector<int> ms;
    for (int k = 1; k <= 12; ++k) { int m = Joaat((base + "_" + std::to_string(k)).c_str()); if (NB(N<int>(N_IS_MODEL_IN_CDIMAGE, m))) { N(N_REQUEST_MODEL, m); ms.push_back(m); } }
    int t0 = Now(); size_t in = 0;
    while (Now() - t0 < 6000) { in = 0; for (int m : ms) in += NB(N<int>(N_HAS_MODEL_LOADED, m)) ? 1 : 0; if (in == ms.size()) break; Wait(50); }
    Log("rooms of %s: %d/%d in after %d ms", base.c_str(), (int)in, (int)ms.size(), Now() - t0);
    if (!ms.empty()) Wait(250);   // a few frames for the entities to take them
    for (int m : ms) N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m);
}
static bool TeleportInside(const InteriorDef &d) {
    int me = Me();
    if (InAnyVehicle()) { N(N_TASK_LEAVE_VEHICLE, me, MyVehicle(), 16); Wait(300); }
    N(N_DO_SCREEN_FADE_OUT, 400);
    Wait(450);
    // go there first (frozen, faded out) so the area and its interior stream in, then look for the interior: from far away
    // (a respawn at the hospital) it is not loaded yet and would not be found
    N(N_SET_ENTITY_COORDS, me, d.x, d.y, d.z + 1.0f, 0, 0, 0, 0);
    N(N_FREEZE_ENTITY_POSITION, me, 1);
    N(N_REQUEST_COLLISION_AT_COORD, d.x, d.y, d.z);
    int id = LoadInterior(d);
    for (int i = 0; id && i < 80 && !NB(N<int>(N_IS_INTERIOR_READY, id)); ++i) Wait(50);
    if (id) WaitRooms(d);
    N(N_REQUEST_COLLISION_AT_COORD, d.x, d.y, d.z);
    Wait(500);
    float gz = GroundAt(d.x, d.y, d.z + 1.5f, -1000.f);
    bool floor = gz > d.z - 4.f && gz < d.z + 1.6f;
    if (floor) N(N_SET_ENTITY_COORDS, me, d.x, d.y, gz + 1.0f, 0, 0, 0, 0);
    if (!id && !floor) { N(N_FREEZE_ENTITY_POSITION, me, 0); return false; }   // nothing to stand on (the caller takes the player out; the screen stays black)
    N(N_SET_ENTITY_HEADING, me, d.h);
    N(N_FREEZE_ENTITY_POSITION, me, 0);
    N(N_SET_GAMEPLAY_CAM_RELATIVE_HEADING, 0.f);
    // what the windows look at comes in behind the fade, as after every move of Online (a flat far from the last place opened on a grey void)
    N(N_NEW_LOAD_SCENE_START_SPHERE, d.x, d.y, d.z + 1.f, 120.f, 0);
    for (int until = Now() + 3500; Now() < until && !NB(N<int>(N_IS_NEW_LOAD_SCENE_LOADED)); ) Wait(50);
    N(N_NEW_LOAD_SCENE_STOP); Wait(200);
    N(N_DO_SCREEN_FADE_IN, 500);
    return true;
}

// ---------------------------------------------------------------- Isla Neón (the map itself is the islaneon DLC built by IslandBuilder)
static const float ISLAND_CX = ISLAND_CENTER[0], ISLAND_CY = ISLAND_CENTER[1];
static int g_islBlip = 0;
static bool IslandNear(const Vec3 &p, float extra = 0.f) { return Dist2(p, V3(ISLAND_CX, ISLAND_CY, 0.f)) < ISLAND_RADIUS + extra; }
static void IslandArrive(float x, float y, float z, float heading) {
    Teleport(x, y, z, heading);
    Vec3 p = Pos(Me());
    Log("island arrive: wanted z %.1f, now at %.1f %.1f %.1f, ground %.1f", z, p.x, p.y, p.z, GroundAt(p.x, p.y, p.z + 5.f, -999.f));
}

// ---------------------------------------------------------------- Vehicle catalogue (Online websites)
struct CatCar { std::string model, name; uint32_t hash; int cls, price; bool weapon; };
static std::vector<CatCar> g_cat;
static std::map<uint32_t, int> g_catByHash;
static const char *CLASS_NAMES[] = {"Compacts", "Sedans", "SUVs", "Coupes", "Muscle", "Sports Classics", "Sports", "Super", "Motorcycles", "Off-Road",
    "Industrial", "Utility", "Vans", "Cycles", "Boats", "Helicopters", "Planes", "Service", "Emergency", "Military", "Commercial", "Trains", "Open Wheel"};
enum Site { SITE_LEGENDARY, SITE_SSASA, SITE_WARSTOCK, SITE_ELITAS, SITE_DOCKTEASE, SITE_COUNT };
static const char *SITE_NAMES[SITE_COUNT] = {"Legendary Motorsport", "Southern S.A. Super Autos", "Warstock Cache & Carry", "Elitas Travel", "Docktease"};
// Add-on vehicles installed in mods/update/x64/dlcpacks (2026-10-18, from gta5-mods.com): price and website by the
// nearest vanilla Online car. They are not in the game's DLC vehicle list (no shop data), so they are listed here.
struct AddonRow { const char *model; int cls, price, site; };
static const AddonRow ADDON_ROWS[] = {
    {"knowayest", 17, 925000, SITE_SSASA},       // Knoway Ocelot E-Stride (self-driving taxi; Knoway.inc)
    {"warrenerc", 1, 1190000, SITE_SSASA},       // Vulcar Warrener Custom (Warrener HKR $1,260,000)
    {"batic", 8, 330000, SITE_SSASA},            // Pegassi Bati 801 Custom
    {"sxkim38", 6, 1450000, SITE_LEGENDARY},     // Kimera EVO38 (Tropos Rallye)
    {"cometmans", 6, 1950000, SITE_LEGENDARY},   // Pfister Comet EVO Monarch (Comet S2 $1,878,000)
    {"ventoux", 7, 2850000, SITE_LEGENDARY},     // Truffade Ventoux (Thrax $2,325,000)
    {"schaft", 6, 135000, SITE_SSASA},           // Benefactor Schafter Restyling (Schafter V12 $116,000)
    {"lexicorn", 6, 1650000, SITE_LEGENDARY},    // Coil Lexicorn (Coil Raiden $1,375,000)
    {"kuruma10", 6, 95000, SITE_SSASA},          // Karin Kuruma 2010 base model (Kuruma $126,350)
    {"tiberius", 7, 2450000, SITE_LEGENDARY},    // Truffade Tiberius (Nero / Thrax)
};
static std::map<uint32_t, int> g_siteOverride;
static int SiteOf(const CatCar &c) {
    auto ov = g_siteOverride.find(c.hash);
    if (ov != g_siteOverride.end()) return ov->second;
    if (c.cls == 14) return SITE_DOCKTEASE;
    if (c.cls == 15 || c.cls == 16) return SITE_ELITAS;
    if (c.weapon || c.cls == 18 || c.cls == 19) return SITE_WARSTOCK;
    if (c.cls == 7 || c.cls == 22 || ((c.cls == 5 || c.cls == 6) && c.price >= 400000)) return SITE_LEGENDARY;
    return SITE_SSASA;
}
static std::string Label(const char *label) {
    if (!label || !*label) return "";
    const char *t = N<const char *>(N_GET_FILENAME_FOR_AUDIO_CONVERSATION, label);
    if (!t || !*t || !std::strcmp(t, "NULL")) return "";
    return t;
}
static void BuildCatalog() {
    static const int base[] = {18000, 30000, 70000, 90000, 60000, 450000, 300000, 1700000, 60000, 120000, 150000, 80000, 45000, 1000, 250000,
                               1500000, 1600000, 60000, 150000, 1800000, 150000, 0, 3000000};
    auto add = [](const std::string &model, uint32_t h, int cls, int price, bool weapon) {
        if (g_catByHash.count(h) || cls == 21) return;
        if (!NB(N<int>(N_IS_MODEL_IN_CDIMAGE, h)) || !NB(N<int>(N_IS_MODEL_A_VEHICLE, h))) return;
        CatCar c; c.model = model; c.hash = h; c.cls = cls; c.price = price; c.weapon = weapon;
        const char *dn = N<const char *>(N_GET_DISPLAY_NAME_FROM_VEHICLE_MODEL, h);
        std::string name = Label(dn);
        if (name.empty()) name = dn && *dn && std::strcmp(dn, "CARNOTFOUND") ? dn : model;
        std::string make = Label(N<const char *>(N_GET_MAKE_NAME_FROM_VEHICLE_MODEL, h));
        c.name = make.empty() || name.rfind(make, 0) == 0 ? name : make + " " + name;
        g_catByHash[h] = (int)g_cat.size();
        g_cat.push_back(c);
    };
    for (const VehRow &r : VEH_ROWS) add(r.model, Joaat(r.model), r.cls, r.price, r.weapon != 0);
    int addons = 0;
    for (const AddonRow &r : ADDON_ROWS) {
        uint32_t h = Joaat(r.model);
        if (!g_catByHash.count(h)) { add(r.model, h, r.cls, r.price, false); if (g_catByHash.count(h)) ++addons; }
        g_siteOverride[h] = r.site;
    }
    Log("catalogue: %d add-on vehicles", addons);
    int n = N<int>(N_GET_NUM_DLC_VEHICLES), extra = 0;
    for (int i = 0; i < n; ++i) {
        uint32_t h = (uint32_t)N<int>(N_GET_DLC_VEHICLE_MODEL, i);
        if (!h || g_catByHash.count(h)) continue;
        int cls = N<int>(N_GET_VEHICLE_CLASS_FROM_NAME, h);
        char hex[16]; std::snprintf(hex, sizeof hex, "0x%08X", h);
        add(hex, h, cls, cls >= 0 && cls <= 22 ? base[cls] : 100000, false);
        extra++;
    }
    std::vector<CatCar> sorted = g_cat;
    std::sort(sorted.begin(), sorted.end(), [](const CatCar &a, const CatCar &b) { return a.price != b.price ? a.price < b.price : a.name < b.name; });
    g_cat = sorted;
    g_catByHash.clear();
    for (int i = 0; i < (int)g_cat.size(); ++i) g_catByHash[g_cat[i].hash] = i;
    Log("catalogue: %d vehicles (%d from the DLC list, %d DLC vehicles in the game)", (int)g_cat.size(), extra, n);
}
static const CatCar *FindCar(const std::string &model) {
    auto it = g_catByHash.find(ModelHash(model));
    return it == g_catByHash.end() ? nullptr : &g_cat[it->second];
}
static std::string CarName(const std::string &model) { const CatCar *c = FindCar(model); return c ? c->name : model; }
static bool AirOrSea(int cls) { return cls == 14 || cls == 15 || cls == 16; }
// Each property garage is the 10-car garage under the city (like Online's high-end garage)
static int GarageSlots(int pi) {
    if (pi < 0) return 0;
    if (!std::strcmp(PROPS[pi].name, "Mile High Club Office")) return 30;
    return PROPS[pi].cars ? PROPS[pi].cars : TYPES[PROPS[pi].type].garage;
}
static int CountIn(const std::string &prop) { int n = 0; for (auto &g : g_garage) if (g.prop == prop) n++; return n; }
static const int MECHANIC_SLOTS = 10;
static std::string FreeGarage() {    // "!" when everything is full
    for (auto &o : g_props) { int i = FindProp(o); if (i >= 0 && GarageSlots(i) > 0 && CountIn(o) < GarageSlots(i)) return o; }
    return CountIn("") < MECHANIC_SLOTS ? "" : "!";
}
static int GarageCapacity() {
    int cap = MECHANIC_SLOTS;
    for (auto &o : g_props) { int i = FindProp(o); if (i >= 0) cap += GarageSlots(i); }
    return cap;
}
static std::string GarageLabel(const std::string &p) { return p.empty() ? "Mechanic" : p == "@air" ? "Hangar" : p == "@sea" ? "Marina" : p; }
static void AssignGarages() {    // vehicles from older saves get a home
    for (auto &g : g_garage) {
        if (g.prop != "?") continue;
        const CatCar *c = FindCar(g.model);
        if (c && AirOrSea(c->cls)) { g.prop = c->cls == 14 ? "@sea" : "@air"; continue; }
        g.prop = "";
        std::string f = FreeGarage();
        g.prop = f == "!" ? "" : f;
    }
}

// ---------------------------------------------------------------- Personal vehicle
static int g_personal = 0, g_personalBlip = 0, g_personalIdx = -1;

// Everything LS Customs can change, as "key=value;..." (see ApplyVehicle)
static std::string CaptureVehicle(int v) {
    std::string d;
    auto add = [&](const char *k, std::initializer_list<int> vals) {
        d += (d.empty() ? "" : ";") + std::string(k) + "=";
        bool first = true;
        for (int x : vals) { d += (first ? "" : ",") + std::to_string(x); first = false; }
    };
    int a = 0, b = 0, c = 0;
    N(N_GET_VEHICLE_COLOURS, v, &a, &b); add("c", {a, b});
    N(N_GET_VEHICLE_EXTRA_COLOURS, v, &a, &b); add("x", {a, b});
    N(N_GET_VEHICLE_EXTRA_COLOUR_5, v, &a); N(N_GET_VEHICLE_EXTRA_COLOUR_6, v, &b); add("ic", {a, b});
    if (NB(N<int>(N_GET_IS_VEHICLE_PRIMARY_COLOUR_CUSTOM, v))) { N(N_GET_VEHICLE_CUSTOM_PRIMARY_COLOUR, v, &a, &b, &c); add("r1", {a, b, c}); }
    if (NB(N<int>(N_GET_IS_VEHICLE_SECONDARY_COLOUR_CUSTOM, v))) { N(N_GET_VEHICLE_CUSTOM_SECONDARY_COLOUR, v, &a, &b, &c); add("r2", {a, b, c}); }
    add("wt", {N<int>(N_GET_VEHICLE_WHEEL_TYPE, v)});
    add("tn", {N<int>(N_GET_VEHICLE_WINDOW_TINT, v)});
    add("ne", {N<int>(N_GET_VEHICLE_NEON_ENABLED, v, 0) & 1, N<int>(N_GET_VEHICLE_NEON_ENABLED, v, 1) & 1, N<int>(N_GET_VEHICLE_NEON_ENABLED, v, 2) & 1, N<int>(N_GET_VEHICLE_NEON_ENABLED, v, 3) & 1});
    N(N_GET_VEHICLE_NEON_COLOUR, v, &a, &b, &c); add("nc", {a, b, c});
    N(N_GET_VEHICLE_TYRE_SMOKE_COLOR, v, &a, &b, &c); add("ts", {a, b, c});
    add("xc", {N<int>(N_GET_VEHICLE_XENON_LIGHT_COLOR_INDEX, v)});
    add("lv", {N<int>(N_GET_VEHICLE_LIVERY, v)});
    add("pt", {N<int>(N_GET_VEHICLE_NUMBER_PLATE_TEXT_INDEX, v)});
    int exists = 0, on = 0;
    for (int i = 0; i <= 14; ++i) if (NB(N<int>(N_DOES_EXTRA_EXIST, v, i))) { exists |= 1 << i; if (NB(N<int>(N_IS_VEHICLE_EXTRA_TURNED_ON, v, i))) on |= 1 << i; }
    add("ex", {exists, on});
    add("ct", {N<int>(N_GET_VEHICLE_MOD_VARIATION, v, 23) & 1});
    add("bp", {NB(N<int>(N_GET_VEHICLE_TYRES_CAN_BURST, v)) ? 0 : 1});
    std::string mods, toggles;
    for (int t = 0; t <= 49; ++t) {
        if (t >= 17 && t <= 22) { if (NB(N<int>(N_IS_TOGGLE_MOD_ON, v, t))) toggles += (toggles.empty() ? "" : ",") + std::to_string(t); continue; }
        int i = N<int>(N_GET_VEHICLE_MOD, v, t);
        if (i >= 0) mods += (mods.empty() ? "" : ",") + std::to_string(t) + ":" + std::to_string(i);
    }
    d += ";m=" + mods + ";tg=" + toggles;
    return d;
}
static void ApplyVehicle(int v, const std::string &d) {
    std::map<std::string, std::vector<std::string>> kv;
    for (auto &e : Split(d, ';')) { size_t q = e.find('='); if (q != std::string::npos) kv[e.substr(0, q)] = Split(e.substr(q + 1), ','); }
    auto I = [&](const char *k, size_t i, int def) { auto it = kv.find(k); return it != kv.end() && i < it->second.size() && !it->second[i].empty() ? std::atoi(it->second[i].c_str()) : def; };
    auto has = [&](const char *k) { return kv.count(k) > 0; };
    N(N_SET_VEHICLE_MOD_KIT, v, 0);
    if (has("wt")) N(N_SET_VEHICLE_WHEEL_TYPE, v, I("wt", 0, 0));
    if (has("c")) N(N_SET_VEHICLE_COLOURS, v, I("c", 0, 0), I("c", 1, 0));
    if (has("x")) N(N_SET_VEHICLE_EXTRA_COLOURS, v, I("x", 0, 0), I("x", 1, 0));
    if (has("ic")) { N(N_SET_VEHICLE_EXTRA_COLOUR_5, v, I("ic", 0, 0)); N(N_SET_VEHICLE_EXTRA_COLOUR_6, v, I("ic", 1, 0)); }
    if (has("r1")) N(N_SET_VEHICLE_CUSTOM_PRIMARY_COLOUR, v, I("r1", 0, 0), I("r1", 1, 0), I("r1", 2, 0));
    if (has("r2")) N(N_SET_VEHICLE_CUSTOM_SECONDARY_COLOUR, v, I("r2", 0, 0), I("r2", 1, 0), I("r2", 2, 0));
    bool custom = I("ct", 0, 0) == 1;
    if (has("m"))
        for (auto &e : kv["m"]) {
            auto p = Split(e, ':');
            if (p.size() != 2) continue;
            int t = std::atoi(p[0].c_str()), i = std::atoi(p[1].c_str());
            if (t >= 17 && t <= 22) N(N_TOGGLE_VEHICLE_MOD, v, t, i == 1);   // old saves kept toggles here
            else N(N_SET_VEHICLE_MOD, v, t, i, custom ? 1 : 0);
        }
    if (has("tg")) for (auto &e : kv["tg"]) if (!e.empty()) N(N_TOGGLE_VEHICLE_MOD, v, std::atoi(e.c_str()), 1);
    if (has("tn")) N(N_SET_VEHICLE_WINDOW_TINT, v, I("tn", 0, 0));
    if (has("ne")) for (int i = 0; i < 4; ++i) N(N_SET_VEHICLE_NEON_ENABLED, v, i, I("ne", i, 0));
    if (has("nc")) N(N_SET_VEHICLE_NEON_COLOUR, v, I("nc", 0, 255), I("nc", 1, 0), I("nc", 2, 255));
    if (has("ts")) N(N_SET_VEHICLE_TYRE_SMOKE_COLOR, v, I("ts", 0, 255), I("ts", 1, 255), I("ts", 2, 255));
    if (has("xc")) N(N_SET_VEHICLE_XENON_LIGHT_COLOR_INDEX, v, I("xc", 0, -1));
    if (has("lv") && I("lv", 0, -1) >= 0) N(N_SET_VEHICLE_LIVERY, v, I("lv", 0, 0));
    if (has("pt")) N(N_SET_VEHICLE_NUMBER_PLATE_TEXT_INDEX, v, I("pt", 0, 0));
    if (has("ex")) { int ex = I("ex", 0, 0), on = I("ex", 1, 0); for (int i = 0; i <= 14; ++i) if (ex & (1 << i)) N(N_SET_VEHICLE_EXTRA, v, i, (on & (1 << i)) ? 0 : 1); }
    if (has("bp")) N(N_SET_VEHICLE_TYRES_CAN_BURST, v, I("bp", 0, 0) ? 0 : 1);
}
static int SpawnOwned(int idx, Vec3 pos, float heading) {
    const GVeh &g = g_garage[idx];
    uint32_t m = ModelHash(g.model);
    if (!LoadModel(m)) return 0;
    int v = N<int>(N_CREATE_VEHICLE, m, pos.x, pos.y, pos.z, heading, 0, 0, 0);
    N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m);
    if (!v) return 0;
    N(N_SET_ENTITY_AS_MISSION_ENTITY, v, 1, 1);
    N(N_SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER, v, 1);
    ApplyVehicle(v, g.data);
    N(N_SET_VEHICLE_NUMBER_PLATE_TEXT, v, g.plate.empty() ? "GORI" : g.plate.c_str());
    N(N_SET_VEHICLE_DIRT_LEVEL, v, 0.f);
    return v;
}
static std::string PlateOf(int v) { const char *p = N<const char *>(N_GET_VEHICLE_NUMBER_PLATE_TEXT, v); std::string s = p ? p : "GORI"; while (!s.empty() && s.back() == ' ') s.pop_back(); while (!s.empty() && s.front() == ' ') s.erase(s.begin()); return s; }
// Copies the current state of the personal vehicle into its garage record; true if anything changed
static bool SyncPersonal() {
    if (!Exists(g_personal) || Dead(g_personal) || g_personalIdx < 0 || g_personalIdx >= (int)g_garage.size()) return false;
    std::string d = CaptureVehicle(g_personal), plate = PlateOf(g_personal);
    GVeh &g = g_garage[g_personalIdx];
    if (d == g.data && plate == g.plate) return false;
    g.data = d; g.plate = plate;
    return true;
}
static int g_lastSync = 0;
static void PersonalSyncTick() {
    if (Now() - g_lastSync < 3000) return;
    g_lastSync = Now();
    if (SyncPersonal()) Save();
}
static void StorePersonal(bool keep) {
    if (!Exists(g_personal)) { g_personal = 0; RemoveBlip(g_personalBlip); return; }
    if (keep && SyncPersonal()) Save();
    RemoveBlip(g_personalBlip);
    int me = Me();
    if (InAnyVehicle() && MyVehicle() == g_personal) { N(N_TASK_LEAVE_VEHICLE, me, g_personal, 16); Wait(800); }
    N(N_SET_ENTITY_AS_MISSION_ENTITY, g_personal, 1, 1);
    N(N_DELETE_VEHICLE, &g_personal);
    g_personal = 0;
}
#include "VehBlips.inc"
static void MakePersonal(int v, int idx) {
    g_personal = v; g_personalIdx = idx;
    RemoveBlip(g_personalBlip);
    g_personalBlip = OwnVehBlip(v, nullptr);
}
static void RequestVehicle(int idx) {
    StorePersonal(true);
    const CatCar *def = FindCar(g_garage[idx].model);
    int cls = def ? def->cls : -1;
    bool air = cls == 15 || cls == 16, boat = cls == 14;
    int me = Me();
    Vec3 mp = Pos(me);
    float heading = N<float>(N_GET_ENTITY_HEADING, me);
    Vec3 pos = mp;
    bool island = IslandNear(mp, 1500.f);
    if (air && island) { pos = V3(ISLAND_RUNWAYA[0], ISLAND_RUNWAYA[1], ISLAND_RUNWAYA[2] + 0.5f); heading = ISLAND_RUNWAYA[3]; }
    else if (boat && island) { pos = V3(ISLAND_PIEREND[0] + 12.f, ISLAND_PIEREND[1], 0.5f); heading = ISLAND_PIEREND[3]; }
    else if (air) { pos = V3(-1146.0f, -3379.0f, 13.9f); heading = 330.f; }
    else if (boat) { pos = V3(-798.0f, -1500.0f, 0.5f); heading = 110.f; }
    else {
        Vec3 fwd = N<Vec3>(N_GET_ENTITY_FORWARD_VECTOR, me);
        Vec3 out{}; float h = heading;
        if (NB(N<int>(N_GET_CLOSEST_VEHICLE_NODE_WITH_HEADING, mp.x + fwd.x * 25.f, mp.y + fwd.y * 25.f, mp.z, &out, &h, 1, 3.0f, 0.0f)) && Dist2(out, mp) < 150.f) { pos = out; heading = h; }
        else pos = V3(mp.x + fwd.x * 6.f, mp.y + fwd.y * 6.f, mp.z + 0.5f);
    }
    int v = SpawnOwned(idx, pos, heading);
    if (!v) { Notify("~r~Delivery failed, try again."); return; }
    if (!boat) N<int>(N_SET_VEHICLE_ON_GROUND_PROPERLY, v, 5.0f);
    MakePersonal(v, idx);
    if (air) Notify(island ? "Your aircraft is waiting on the ~b~Isla Neon airstrip~s~." : "Your aircraft is waiting at ~b~LSIA~s~.");
    else if (boat) Notify(island ? "Your boat is waiting at the ~b~Isla Neon pier~s~." : "Your boat is waiting at the ~b~Puerto Del Sol marina~s~.");
    else Notify("Your mechanic left your vehicle ~b~nearby~s~.");
}

// ---------------------------------------------------------------- Properties in the world
static int g_inside = -1;                 // property we are inside of
static std::map<int, Vec3> g_extSnap;     // entrances moved onto walkable ground
static std::map<int, int> g_propBlip;

static Vec3 PropSeed(int i) { return V3(PROPS[i].x, PROPS[i].y, PROPS[i].z); }
static Vec3 PropExt(int i) {
    if (const OBuilding *b = BuildingOf(i)) {   // GTA Online's walk-in marker (garages: the garage door)
        const OEntrance *e = EntranceOf(b, 1);
        if (!e) e = EntranceOf(b, 2);
        if (e) return V3(e->mx, e->my, e->mz);
    }
    auto it = g_extSnap.find(i); return it == g_extSnap.end() ? PropSeed(i) : it->second;
}
static const InteriorDef *PropInterior(int i) { return FindInterior(PROPS[i].interior); }
static void RefreshPropertyBlips() {
    for (auto &kv : g_propBlip) { int b = kv.second; RemoveBlip(b); }
    g_propBlip.clear();
    std::set<int> buildings;
    for (auto &o : g_props) {
        int i = FindProp(o);
        if (i < 0 || PROPS[i].type == T_KOSATKA) continue;
        if (PROPS[i].ob >= 0 && !buildings.insert(PROPS[i].ob).second && g_spawnProp != o) continue;   // one blip per building
        const TypeInfo &t = TYPES[PROPS[i].type];
        g_propBlip[i] = CoordBlip(PropExt(i), t.blip, t.colour, PROPS[i].name, true);
    }
}
static int SpawnGarage(int pi, int page, bool movePlayer);
static InteriorDef CustomisedInterior(int pi, const InteriorDef &d, std::string &ipls, std::string &sets, std::vector<std::string> &unsets);
// ---------------------------------------------------------------- GTA Online interiors + cutscenes
// O_PROPS rows come first in PROPS, so PROPS[i] for i < NO_PROPS has its GTA Online interior frame.
static const OInterior *PIntOf(int i) {
    if (i >= 0 && i < NO_PROPS) return &O_PINT[i];
    int k = NaptIndexOfProp(i);   // the new apartments: their template's frame, moved (NewApartments.inc)
    return k >= 0 ? &g_naptPint[k] : nullptr;
}
// GTA Online's func_48: an interior point of the template (metadata block, read by the game itself)
// moved from the template's origin to this property's origin. Point 6 = where you appear when you
// come in, points 1-2 = the exit area at the apartment's front door.
static bool OnlinePoint(int i, int id, Vec3 &p, float &h, float *pitch = nullptr) {
    const OInterior *t = PIntOf(i);
    if (!t) return false;
    h = 0.f;
    if (pitch) *pitch = 0.f;
    if (t->lit) {
        if (id == 6) { p = V3(t->spx, t->spy, t->spz); h = t->sph; return true; }
        if (id == 1) { p = V3(t->ax, t->ay, t->az); return true; }
        if (id == 2) { p = V3(t->bx, t->by, t->bz); return true; }
        return false;
    }
    if (t->map < 0) return false;
    struct { float x, p0, y, p1, z, p2; } pos = {}, rot = {};
    if (!NB(N<int>(N_GET_BASE_ELEMENT_LOCATION_FROM_METADATA_BLOCK, &pos, &rot, id, t->map)) || (pos.x == 0.f && pos.y == 0.f)) return false;
    float d = (t->orot - t->trot) * 3.14159265f / 180.f, c = std::cos(d), sn = std::sin(d);
    float vx = pos.x - t->tx, vy = pos.y - t->ty;
    p = V3(t->ox + vx * c - vy * sn, t->oy + vx * sn + vy * c, t->oz + pos.z - t->tz);
    h = rot.z + (t->orot - t->trot);
    if (pitch) *pitch = rot.x;
    return true;
}
static bool InOnlineExitArea(int i, int ped) {
    Vec3 a, b; float h;
    if (!OnlinePoint(i, 1, a, h) || !OnlinePoint(i, 2, b, h)) return false;
    return NB(N<int>(N_IS_ENTITY_IN_ANGLED_AREA, ped, a.x, a.y, a.z, b.x, b.y, b.z, PIntOf(i)->w, 0, 1, 0));
}
static const OScene *SceneOf(int bid, int kind) {
    for (int k = 0; k < NO_SCENES; ++k) if (O_SCENES[k].bid == bid && O_SCENES[k].kind == kind) return &O_SCENES[k];
    return nullptr;
}
// scripted cameras (GTA Online's func_6691: a -> b interpolation with hand shake)
static int g_scCamA = 0, g_scCamB = 0;
static int SceneCam(float x, float y, float z, float rx, float ry, float rz, float fov) {
    int c = N<int>(N_CREATE_CAM, "DEFAULT_SCRIPTED_CAMERA", 0);
    N(N_SET_CAM_COORD, c, x, y, z);
    N(N_SET_CAM_ROT, c, rx, ry, rz, 2);
    N(N_SET_CAM_FOV, c, fov);
    return c;
}
static void SceneEnd(bool blend) {
    N(N_RENDER_SCRIPT_CAMS, 0, blend ? 1 : 0, blend ? 1000 : 0, 1, 0, 0);
    if (g_scCamA) N(N_DESTROY_CAM, g_scCamA, 0);
    if (g_scCamB) N(N_DESTROY_CAM, g_scCamB, 0);
    g_scCamA = g_scCamB = 0;
}
static void SceneShot(const OScene &sc) {
    SceneEnd(false);
    g_scCamA = SceneCam(sc.ax, sc.ay, sc.az, sc.arx, sc.ary, sc.arz, sc.fov);
    g_scCamB = SceneCam(sc.bx, sc.by, sc.bz, sc.brx, sc.bry, sc.brz, sc.fov);
    N(N_SHAKE_CAM, g_scCamA, "HAND_SHAKE", sc.shake);
    N(N_SHAKE_CAM, g_scCamB, "HAND_SHAKE", sc.shake);
    if (sc.dur > 0.1f) N(N_SET_CAM_ACTIVE_WITH_INTERP, g_scCamB, g_scCamA, (int)(sc.dur * 1000.f), 1, 1);
    else N(N_SET_CAM_ACTIVE, g_scCamA, 1);
    N(N_RENDER_SCRIPT_CAMS, 1, 0, 3000, 1, 0, 0);
}
static void SceneStill(const OCamShot &c) {   // one fixed shot (the building cameras f_1922)
    SceneEnd(false);
    g_scCamA = SceneCam(c.x, c.y, c.z, c.rx, c.ry, c.rz, c.fov > 1.f ? c.fov : 50.f);
    N(N_SHAKE_CAM, g_scCamA, "HAND_SHAKE", 0.25f);
    N(N_SET_CAM_ACTIVE, g_scCamA, 1);
    N(N_RENDER_SCRIPT_CAMS, 1, 0, 3000, 1, 0, 0);
}
static void SceneLookAt(Vec3 from, Vec3 at, float fov) {   // generic shot for Gori Online's own properties
    SceneEnd(false);
    g_scCamA = N<int>(N_CREATE_CAM, "DEFAULT_SCRIPTED_CAMERA", 0);
    N(N_SET_CAM_COORD, g_scCamA, from.x, from.y, from.z);
    N(N_POINT_CAM_AT_COORD, g_scCamA, at.x, at.y, at.z);
    N(N_SET_CAM_FOV, g_scCamA, fov);
    N(N_SHAKE_CAM, g_scCamA, "HAND_SHAKE", 0.2f);
    N(N_SET_CAM_ACTIVE, g_scCamA, 1);
    N(N_RENDER_SCRIPT_CAMS, 1, 0, 3000, 1, 0, 0);
}
// runs the scene for up to ms (ends earlier when done() says so); the player only watches
static void SceneRun(int ms, const std::function<bool()> &done, int minMs = 1200) {
    int until = Now() + ms, minEnd = Now() + minMs;
    while (Now() < until && !(Now() > minEnd && done && done())) {
        N(N_HIDE_HUD_AND_RADAR_THIS_FRAME);
        N(N_DISABLE_ALL_CONTROL_ACTIONS, 0);
        Wait(0);
    }
}
static void GoToProperty(int i);
static bool HasShot(const OCamShot &c) { return c.x != 0.f || c.y != 0.f; }
static Vec3 Ahead(Vec3 p, float heading, float d) { float r = heading * 3.14159265f / 180.f; return V3(p.x - std::sin(r) * d, p.y + std::cos(r) * d, p.z); }
static Vec3 CamBehind(Vec3 p, float heading, float back, float side, float up) {
    float r = heading * 3.14159265f / 180.f;
    return V3(p.x + std::sin(r) * back + std::cos(r) * side, p.y - std::cos(r) * back + std::sin(r) * side, p.z + up);
}
static void WalkRoute(const float r[3][3]) {
    int me = Me();
    N(N_TASK_FLUSH_ROUTE);
    for (int k = 0; k < 3; ++k) N(N_TASK_EXTEND_ROUTE, r[k][0], r[k][1], r[k][2]);
    N(N_TASK_FOLLOW_POINT_ROUTE, me, 1.0f, 0);
}
static void WalkTo(Vec3 p, float heading) { N(N_TASK_GO_STRAIGHT_TO_COORD, Me(), p.x, p.y, p.z, 1.0f, 8000, heading, 0.25f); }
static void DriveTo(int veh, Vec3 p, float speed) {
    N(N_TASK_VEHICLE_DRIVE_TO_COORD, Me(), veh, p.x, p.y, p.z, speed, 0, N<int>(N_GET_ENTITY_MODEL, veh), 262144, 1.0f, 100.f);
}

// walking up to the building door (GTA Online's entry cutscene, am_mp_property_ext func_6689)
static void CutsceneWalkIn(int i) {
    const OBuilding *b = BuildingOf(i);
    const OEntrance *we = EntranceOf(b, 1);
    Vec3 mp = Pos(Me());
    if (InAnyVehicle()) return;
    if (b && we) {
        if (std::hypot(mp.x - we->mx, mp.y - we->my) > 12.f) return;        // fast travel etc.: no walk-in
        const OScene *sc = SceneOf(b->id, 1);
        if (!sc) return;
        SceneShot(*sc);
        WalkRoute(sc->r);
        Vec3 last = V3(sc->r[2][0], sc->r[2][1], sc->r[2][2]);
        (void)last;
        SceneRun((int)((sc->dur + sc->extra) * 1000.f), nullptr, (int)((sc->dur + sc->extra) * 1000.f));
    } else {                                                              // Gori Online's own properties
        Vec3 e = PropExt(i);
        if (std::hypot(mp.x - e.x, mp.y - e.y) > 12.f) return;
        float h = N<float>(N_GET_ENTITY_HEADING, Me());
        Vec3 at = Ahead(mp, h, 4.f);
        at.z += 0.8f;
        SceneLookAt(CamBehind(mp, h, 3.8f, 1.1f, 1.7f), at, 50.f);   // behind and above: the way you came is clear
        WalkTo(Ahead(mp, h, 3.f), h);
        SceneRun(2600, nullptr, 2600);
    }
    N(N_DO_SCREEN_FADE_OUT, 400);
    Wait(450);
    N(N_CLEAR_PED_TASKS, Me());
    SceneEnd(false);
}
// stepping out of the building door onto the street (GTA Online puts you at f_146[0].f_8)
static void CutsceneWalkOut(int i) {
    const OBuilding *b = BuildingOf(i);
    const OEntrance *we = EntranceOf(b, 1);
    int me = Me();
    if (b && we) {
        const OScene *sc = SceneOf(b->id, 1);
        Vec3 to = V3(b->fx, b->fy, b->fz);
        bool route = sc && (sc->r[0][0] != sc->r[2][0] || sc->r[0][1] != sc->r[2][1]);   // camera-only scenes have no route
        Vec3 from = route ? V3(sc->r[1][0], sc->r[1][1], sc->r[1][2]) : V3(we->sx, we->sy, we->sz);
        Vec3 st = V3(we->sx, we->sy, we->sz);
        float h0 = route ? std::atan2(-(sc->r[0][0] - from.x), sc->r[0][1] - from.y) * 180.f / 3.14159265f : b->fh;
        if (std::hypot(to.x - st.x, to.y - st.y) > 8.f) to = Ahead(st, std::atan2(-(st.x - sc->r[0][0]), st.y - sc->r[0][1]) * 180.f / 3.14159265f, 3.f);   // far street spot: just step out
        TeleportExact(from.x, from.y, from.z, h0);   // fades in: cover it with the shot
        N(N_DO_SCREEN_FADE_OUT, 0);
        if (HasShot(b->cam[0])) SceneStill(b->cam[0]);
        else if (sc) SceneShot(*sc);
        else SceneLookAt(CamBehind(to, b->fh, -5.f, 1.5f, 1.3f), from, 45.f);
        N(N_DO_SCREEN_FADE_IN, 500);
        N(N_TASK_FLUSH_ROUTE);
        if (route) N(N_TASK_EXTEND_ROUTE, sc->r[0][0], sc->r[0][1], sc->r[0][2]);
        N(N_TASK_EXTEND_ROUTE, to.x, to.y, to.z);
        N(N_TASK_FOLLOW_POINT_ROUTE, me, 1.0f, 0);
        SceneRun(5000, [to] { return std::hypot(Pos(Me()).x - to.x, Pos(Me()).y - to.y) < 0.8f; }, 3000);
        N(N_SET_GAMEPLAY_CAM_RELATIVE_HEADING, 0.f);
        SceneEnd(true);
        return;
    }
    GoToProperty(i);                                                      // Gori Online's own properties
    Vec3 p = Pos(me);
    float h = N<float>(N_GET_ENTITY_HEADING, me);
    if (PROPS[i].type >= T_SALVAGE) {   // Online's door points: step out towards the nearest pavement (the navmesh), not through the shop front
        Vec3 st{};
        if (!NB(N<int>(N_GET_SAFE_COORD_FOR_PED, p.x, p.y, p.z, 1, &st, 16)) || Dist(st, p) < 1.5f || Dist(st, p) > 12.f) { SceneEnd(true); return; }
        h = std::atan2(-(st.x - p.x), st.y - p.y) * 180.f / 3.14159265f;
        N(N_SET_ENTITY_HEADING, me, h);
        SceneLookAt(CamBehind(p, h, -6.f, 1.5f, 2.6f), V3(p.x, p.y, p.z + 0.3f), 45.f);
        WalkTo(st, h);
        SceneRun(2400, nullptr);
        N(N_SET_GAMEPLAY_CAM_RELATIVE_HEADING, 0.f);
        SceneEnd(true);
        return;
    }
    SceneLookAt(CamBehind(p, h, -6.f, 1.5f, 2.6f), V3(p.x, p.y, p.z + 0.3f), 45.f);
    WalkTo(Ahead(p, h, 3.f), h);
    SceneRun(2400, nullptr);
    N(N_SET_GAMEPLAY_CAM_RELATIVE_HEADING, 0.f);
    SceneEnd(true);
}
// driving up to the garage door (building garage camera f_1922[1])
// walking into the garage on foot
// driving out of the garage (GTA Online's func_6746 / func_6763); the screen is faded out on entry
// walking out of the garage door (GTA Online's func_6769 / func_6773)
static float HeadingTo(Vec3 a, Vec3 b) { return std::atan2(-(b.x - a.x), b.y - a.y) * 180.f / 3.14159265f; }
static Vec3 RoutePt(const OScene &sc, int k) { return V3(sc.r[k][0], sc.r[k][1], sc.r[k][2]); }
// driving into the garage (GTA Online's func_6745/func_6763: the car goes down/through to the shutter)
static void CutsceneDriveIn(int i, int veh) {
    const OBuilding *b = BuildingOf(i);
    const OEntrance *ge = EntranceOf(b, 2);
    const OScene *sc = b ? SceneOf(b->id, 2) : nullptr;
    Vec3 vp = Pos(veh);
    if (sc && std::hypot(vp.x - sc->sx, vp.y - sc->sy) < 25.f) {
        Vec3 to = RoutePt(*sc, 0);
        SceneShot(*sc);
        DriveTo(veh, to, 5.f);
        SceneRun(std::min(8000, (int)(sc->dur * 1000.f)), [veh, to] { Vec3 p = Pos(veh); return std::hypot(p.x - to.x, p.y - to.y) < 3.f; }, 3500);
    } else if (b && ge) {
        if (std::hypot(vp.x - ge->mx, vp.y - ge->my) > 20.f) return;
        Vec3 door = V3(ge->dx, ge->dy, ge->dz);
        Vec3 past = Ahead(door, HeadingTo(vp, door), 4.f);
        if (HasShot(b->cam[1])) SceneStill(b->cam[1]);
        else SceneLookAt(CamBehind(vp, N<float>(N_GET_ENTITY_HEADING, veh), 7.f, 3.f, 2.f), door, 45.f);
        DriveTo(veh, past, 4.f);
        SceneRun(3500, [veh, past] { Vec3 p = Pos(veh); return std::hypot(p.x - past.x, p.y - past.y) < 2.5f; }, 2800);
    } else {
        float h = N<float>(N_GET_ENTITY_HEADING, veh);
        SceneLookAt(CamBehind(vp, h, 7.f, 2.5f, 2.f), Ahead(vp, h, 6.f), 45.f);
        DriveTo(veh, Ahead(vp, h, 10.f), 4.f);
        SceneRun(2400, nullptr, 2400);
    }
    N(N_DO_SCREEN_FADE_OUT, 400);
    Wait(450);
    SceneEnd(false);
}
// walking into the garage (GTA Online's func_6769/func_6773)
static void CutsceneWalkToGarage(int i) {
    const OBuilding *b = BuildingOf(i);
    const OEntrance *ge = EntranceOf(b, 2);
    const OScene *sc = b ? SceneOf(b->id, 3) : nullptr;
    Vec3 mp = Pos(Me());
    if (!b || !ge || std::hypot(mp.x - ge->mx, mp.y - ge->my) > 12.f) return;
    if (sc) {
        SceneShot(*sc);
        WalkRoute(sc->r);
        SceneRun((int)(sc->dur * 1000.f), nullptr, (int)(sc->dur * 1000.f));
    } else {
        Vec3 door = V3(ge->dx, ge->dy, ge->dz);
        Vec3 past = Ahead(door, HeadingTo(mp, door), 2.f);
        if (HasShot(b->cam[1])) SceneStill(b->cam[1]);
        else SceneLookAt(CamBehind(mp, N<float>(N_GET_ENTITY_HEADING, Me()), 4.f, 2.f, 1.2f), door, 45.f);
        WalkTo(past, HeadingTo(mp, door));
        SceneRun(3000, nullptr, 3000);
    }
    N(N_DO_SCREEN_FADE_OUT, 400);
    Wait(450);
    N(N_CLEAR_PED_TASKS, Me());
    SceneEnd(false);
}
// driving out of the garage: the way in, backwards (shutter -> street); the screen is faded out on entry
static void CutsceneDriveOut(int pi, int v) {
    const OBuilding *b = BuildingOf(pi);
    const OEntrance *ge = EntranceOf(b, 2);
    const OScene *sc = b ? SceneOf(b->id, 2) : nullptr;
    Vec3 from, to;
    if (sc) { from = RoutePt(*sc, 0); to = V3(sc->sx, sc->sy, sc->sz); }
    else if (b && ge) { from = V3(ge->sx, ge->sy, ge->sz); to = V3(b->vx, b->vy, b->vz); }
    else { from = Pos(v); to = Ahead(from, N<float>(N_GET_ENTITY_HEADING, v), 12.f); }
    float h = HeadingTo(from, to);
    N(N_SET_ENTITY_COORDS, v, from.x, from.y, from.z + 0.3f, 0, 0, 0, 0);
    N(N_SET_ENTITY_HEADING, v, h);
    N(N_REQUEST_COLLISION_AT_COORD, to.x, to.y, to.z);
    Wait(300);
    N<int>(N_SET_VEHICLE_ON_GROUND_PROPERLY, v, 5.0f);
    N(N_SET_VEHICLE_ENGINE_ON, v, 1, 1, 0);
    if (sc) SceneShot(*sc);
    else if (b && HasShot(b->cam[1])) SceneStill(b->cam[1]);
    else { Vec3 c = Ahead(to, h, 4.f); c.z += 1.5f; SceneLookAt(c, from, 45.f); }
    N(N_DO_SCREEN_FADE_IN, 500);
    DriveTo(v, to, 6.f);
    SceneRun(sc ? std::min(7000, (int)(sc->dur * 1000.f)) : 4000, [v, to] { Vec3 p = Pos(v); return std::hypot(p.x - to.x, p.y - to.y) < 3.f; }, 3000);
    if (b && sc) {   // then on to GTA Online's street exit point, under player control
        N(N_CLEAR_PED_TASKS, Me());
    }
    N(N_CLEAR_PED_TASKS, Me());
    N(N_SET_GAMEPLAY_CAM_RELATIVE_HEADING, 0.f);
    SceneEnd(true);
}
// walking out of the garage: the way in, backwards
static void CutsceneGarageWalkOut(int pi) {
    const OBuilding *b = BuildingOf(pi);
    const OScene *sc = b ? SceneOf(b->id, 3) : nullptr;
    const OEntrance *ge = EntranceOf(b, 2);
    if (!b) { GoToProperty(pi); return; }
    int me = Me();
    if (sc) {
        Vec3 from = RoutePt(*sc, 2), to = V3(sc->sx, sc->sy, sc->sz);
        TeleportExact(from.x, from.y, from.z, HeadingTo(from, RoutePt(*sc, 1)));
        N(N_DO_SCREEN_FADE_OUT, 0);
        SceneShot(*sc);
        N(N_DO_SCREEN_FADE_IN, 500);
        N(N_TASK_FLUSH_ROUTE);
        N(N_TASK_EXTEND_ROUTE, sc->r[1][0], sc->r[1][1], sc->r[1][2]);
        N(N_TASK_EXTEND_ROUTE, sc->r[0][0], sc->r[0][1], sc->r[0][2]);
        N(N_TASK_EXTEND_ROUTE, to.x, to.y, to.z);
        N(N_TASK_FOLLOW_POINT_ROUTE, me, 1.0f, 0);
        SceneRun(std::max(4000, (int)(sc->dur * 1000.f)), [to] { return std::hypot(Pos(Me()).x - to.x, Pos(Me()).y - to.y) < 0.8f; }, 3000);
    } else if (ge) {
        Vec3 st = V3(ge->sx, ge->sy, ge->sz), to = V3(b->fx, b->fy, b->fz);
        TeleportExact(st.x, st.y, st.z, HeadingTo(st, to));
        N(N_DO_SCREEN_FADE_OUT, 0);
        if (HasShot(b->cam[1])) SceneStill(b->cam[1]); else SceneLookAt(CamBehind(st, b->fh, -5.f, 1.5f, 1.3f), st, 45.f);
        N(N_DO_SCREEN_FADE_IN, 500);
        WalkTo(to, b->fh);
        SceneRun(3500, [to] { return std::hypot(Pos(Me()).x - to.x, Pos(Me()).y - to.y) < 0.6f; }, 2500);
    } else { GoToProperty(pi); return; }
    N(N_CLEAR_PED_TASKS, me);
    N(N_SET_GAMEPLAY_CAM_RELATIVE_HEADING, 0.f);
    SceneEnd(true);
}

static bool g_noWalkIn = false;   // a respawn at home: straight inside, no walk-in scene
static void EnterProperty(int i) {
    const InteriorDef *d0 = PropInterior(i);
    if (!d0) return;
    bool noWalk = g_noWalkIn;
    g_noWalkIn = false;
    std::string ipls, sets;
    InteriorDef cd = CustomisedInterior(i, *d0, ipls, sets, g_unsets);
    if (!std::strcmp(d0->id, "datacenter")) {
        BizState *b = BizOf(PROPS[i].name);
        int prod = b ? (int)std::ceil(b->stock / 20.f) : 0, sup = b ? (int)std::ceil(b->supplies / 20.f) : 0;
        for (int k = 1; k <= 5; ++k) {
            char pb[24], sb[24]; std::snprintf(pb, sizeof pb, "dc_product_%02d", k); std::snprintf(sb, sizeof sb, "dc_supplies_%02d", k);
            if (k <= prod) sets += std::string(";") + pb; else g_unsets.push_back(pb);
            if (k <= sup) sets += std::string(";") + sb; else g_unsets.push_back(sb);
        }
        cd.sets = sets.c_str();
    }
    if (!std::strcmp(d0->id, "office_mhc")) {
        long long money = BankBalance(); if (money < 0) money = GetCash();
        int lvl = (int)std::min(10LL, std::max(0LL, money / 1000000));
        for (int k = 1; k <= 10; ++k) { char b[16]; std::snprintf(b, sizeof b, "cash_set_%02d", k); if (k <= lvl) sets += std::string(";") + b; else g_unsets.push_back(b); }
        // the swag displays fill up with the special cargo in your warehouses (one more piece every 10 crates)
        static const char *SWAG[] = {"swag_art", "swag_jewelwatch", "swag_booze_cigs", "swag_electronic", "swag_guns", "swag_silver",
                                     "swag_gems", "swag_furcoats", "swag_ivory", "swag_med", "swag_drugstatue", "swag_pills"};
        int crates = 0;
        for (int k = 0; k < NPROPS; ++k) if (PROPS[k].type == T_WAREHOUSE && Owns(PROPS[k].name)) { BizState *b = BizOf(PROPS[k].name); if (b) crates += (int)b->stock; }
        int nswag = std::min(12, (crates + 9) / 10);
        for (int k = 0; k < 12; ++k) { if (k < nswag) sets += std::string(";") + SWAG[k]; else g_unsets.push_back(SWAG[k]); }
        cd.sets = sets.c_str();
    }
    Vec3 sp; float sh;
    bool onlineSpot = OnlinePoint(i, 6, sp, sh);
    if (onlineSpot && std::hypot(sp.x - d0->x, sp.y - d0->y) > 60.f) {   // the metadata block read was another template's: not this interior
        Log("interior %s: online spot %.1f %.1f %.1f is %.0f m away, using the interior's own", d0->id, sp.x, sp.y, sp.z, std::hypot(sp.x - d0->x, sp.y - d0->y));
        onlineSpot = false;
    }
    if (onlineSpot) {   // GTA Online's spot at the front door, facing away from the door
        cd.x = sp.x; cd.y = sp.y; cd.z = sp.z; cd.h = std::fmod(sh + 180.f, 360.f);
        Vec3 da, db; float dh;
        if (OnlinePoint(i, 1, da, dh) && OnlinePoint(i, 2, db, dh)) {
            Vec3 door = V3((da.x + db.x) * 0.5f, (da.y + db.y) * 0.5f, sp.z);
            if (std::hypot(sp.x - door.x, sp.y - door.y) > 0.3f) cd.h = std::atan2(-(sp.x - door.x), sp.y - door.y) * 180.f / 3.14159265f;
        }
    }
    const InteriorDef *d = &cd;
    if (!noWalk) CutsceneWalkIn(i);
    if (!TeleportInside(*d)) {   // never leave the player in the air: back to the front door
        Log("interior %s: no interior or floor at %.1f %.1f %.1f, back outside", d->id, d->x, d->y, d->z);
        GoToProperty(i);
        return;
    }
    g_inside = i;
    if (onlineSpot && !noWalk) {   // walking in from the front door
        Vec3 cp; float ch, pitch;
        float h = cd.h;
        (void)cp; (void)ch; (void)pitch;
        Vec3 c = CamBehind(sp, h, 0.55f, 0.45f, 0.75f), at = Ahead(sp, h, 6.f);
        at.z += 0.4f;
        SceneLookAt(c, at, 55.f);
        WalkTo(Ahead(sp, h, 1.5f), h);
        SceneRun(2200, nullptr, 1800);
        N(N_SET_GAMEPLAY_CAM_RELATIVE_HEADING, 0.f);
        SceneEnd(true);
    }
    if (PROPS[i].type == T_HANGAR) SpawnGarage(i, 0, false);      // your aircraft are parked inside, like Online
    if (TYPES[PROPS[i].type].business) Notify("Open the interaction menu (~b~M~s~) to manage this business.");
}
// Ventures.inc's businesses use Online's door locates, which can sit under an awning or just inside the shop front
// (no collision there in story mode): the first visit looks for real ground around the point and keeps that spot
// as the entrance (g_extSnap, like SnapEntrance does for Gori's own properties).
static Vec3 VentureDoor(int i) {
    auto it = g_extSnap.find(i);
    if (it != g_extSnap.end()) return it->second;
    Vec3 p = V3(PROPS[i].x, PROPS[i].y, PROPS[i].z);
    auto groundNear = [&](float x, float y, float &gz) {
        return NB(N<int>(N_GET_GROUND_Z_FOR_3D_COORD, x, y, p.z + 1.0f, &gz, 0, 0)) && std::fabs(gz - (p.z - 1.0f)) < 1.6f;
    };
    float gz = 0.f;
    if (groundNear(p.x, p.y, gz)) { g_extSnap[i] = V3(p.x, p.y, gz + 1.0f); return g_extSnap[i]; }
    for (float r = 1.5f; r <= 7.f; r += 1.f)
        for (int k = 0; k < 16; ++k) {
            float a = k * 3.14159265f / 8.f, x = p.x + std::cos(a) * r, y = p.y + std::sin(a) * r;
            if (groundNear(x, y, gz)) { g_extSnap[i] = V3(x, y, gz + 1.0f); Log("venture door %s: moved %.1f m to %.2f %.2f %.2f", PROPS[i].name, r, x, y, gz); return g_extSnap[i]; }
        }
    Log("venture door %s: no ground found near the door", PROPS[i].name);
    return p;
}
static void VentureGoTo(int i) {
    int me = Me(), mover = InAnyVehicle() ? MyVehicle() : me;
    Vec3 p = V3(PROPS[i].x, PROPS[i].y, PROPS[i].z);
    N(N_DO_SCREEN_FADE_OUT, 500); Wait(600);
    N(N_SET_ENTITY_COORDS, mover, p.x, p.y, p.z + 1.0f, 0, 0, 0, 0);
    N(N_FREEZE_ENTITY_POSITION, mover, 1);
    N(N_REQUEST_COLLISION_AT_COORD, p.x, p.y, p.z);
    for (int k = 0; k < 60 && !NB(N<int>(N_HAS_COLLISION_LOADED_AROUND_ENTITY, mover)); ++k) Wait(50);
    Wait(300);
    Vec3 d = VentureDoor(i);
    float h = Dist(d, p) > 0.5f ? std::atan2(-(p.x - d.x), p.y - d.y) * 180.f / 3.14159265f : PROPS[i].h;   // facing the door
    N(N_SET_ENTITY_COORDS, mover, d.x, d.y, d.z - 0.5f, 0, 0, 0, 0);
    N(N_SET_ENTITY_HEADING, mover, h);
    N(N_FREEZE_ENTITY_POSITION, mover, 0);
    Wait(300);
    N(N_DO_SCREEN_FADE_IN, 500);
}
static void GoToProperty(int i) {
    if (const OBuilding *b = BuildingOf(i)) { TeleportExact(b->fx, b->fy, b->fz, b->fh); return; }   // where GTA Online puts you outside
    Vec3 e = PropExt(i);
    if (PROPS[i].type == T_VILLA) IslandArrive(e.x, e.y, e.z, PROPS[i].h);
    else if (PROPS[i].type == T_KOSATKA) EnterProperty(i);
    else if (PROPS[i].type >= T_SALVAGE) VentureGoTo(i);   // Online's own door points (Ventures.inc)
    else Teleport(e.x, e.y, e.z, PROPS[i].h);
}
static void ExitProperty() {
    int i = g_inside;
    g_inside = -1;
    if (i < 0) return;
    if (PROPS[i].type == T_KOSATKA) { Teleport(-1600.f, -1050.f, 13.0f, 230.f); return; }   // Del Perro pier
    if (PROPS[i].type == T_VILLA) { GoToProperty(i); return; }
    CutsceneWalkOut(i);
}
static void SnapEntrance(int i) {
    if (BuildingOf(i)) return;   // GTA Online's points are exact
    if (g_extSnap.count(i) || PROPS[i].type == T_VILLA || PROPS[i].type == T_KOSATKA || PROPS[i].type >= T_SALVAGE) return;
    Vec3 seed = PropSeed(i), out{};
    if (!std::strcmp(PROPS[i].interior, "office_mhc") || PROPS[i].type == T_DATACENTER) {   // our own doors on the new plaza: the navmesh there is still the old site's
        g_extSnap[i] = V3(seed.x, seed.y, GroundAt(seed.x, seed.y, seed.z + 3.f, seed.z - 1.f) + 1.0f);
        return;
    }
    if (NB(N<int>(N_GET_SAFE_COORD_FOR_PED, seed.x, seed.y, seed.z, 1, &out, 28)) && Dist(out, seed) < 30.f) {
        g_extSnap[i] = V3(out.x, out.y, out.z + 1.0f);
    } else {
        float gz = GroundAt(seed.x, seed.y, seed.z + 5.f, seed.z - 1.0f);
        g_extSnap[i] = V3(seed.x, seed.y, gz + 1.0f);
    }
    auto b = g_propBlip.find(i);
    if (b != g_propBlip.end()) { Vec3 p = g_extSnap[i]; N(N_SET_BLIP_COORDS, b->second, p.x, p.y, p.z); }
}
static void EnterGarage(int pi, int veh, int page = 0);
static void StoreAircraft(int pi, int v);
static int GarageSlots(int pi);
// GTA Online's entrance corona: blue cylinder 0.75 m wide, 0.25 m below the ground under the marker.
static std::map<long long, float> g_markerGround;
static void OnlineMarker(const OEntrance &e) {
    long long key = (long long)(e.mx * 10.f) * 1000003LL + (long long)(e.my * 10.f);
    auto it = g_markerGround.find(key);
    if (it == g_markerGround.end()) {
        float gz = 0.f;
        if (!NB(N<int>(N_GET_GROUND_Z_FOR_3D_COORD, e.mx + 0.5f, e.my, e.mz + 0.5f, &gz, 0, 0)) || gz < e.mz - 3.f) gz = e.mz;
        it = g_markerGround.emplace(key, gz).first;
    }
    N(N_DRAW_MARKER, 1, e.mx, e.my, it->second - 0.25f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.75f, 0.75f, 0.75f, 93, 182, 229, 255, 0, 0, 2, 0, (const char *)nullptr, (const char *)nullptr, 0);
}
static int g_unitChoice = 0;   // which owned unit of a building the entrance prompt offers
static void OnlineBuildingsTick(Vec3 mp, bool onFoot) {
    // owned properties grouped by GTA Online building
    std::map<int, std::vector<int>> owned;
    for (auto &o : g_props) { int i = FindProp(o); if (i >= 0 && PROPS[i].ob >= 0) owned[PROPS[i].ob].push_back(i); }
    for (auto &kv : owned) {
        const OBuilding &b = *BldAt(kv.first);
        const std::vector<int> &units = kv.second;
        for (int k = 0; k < b.ne; ++k) {
            const OEntrance &e = b.e[k];
            Vec3 m = V3(e.mx, e.my, e.mz);
            float d = Dist(mp, m);
            if (d > 60.f) continue;
            bool garageDoor = e.kind == 2;
            if (onFoot || garageDoor) OnlineMarker(e);
            if (g_menuOpen) continue;
            bool inside = false;
            if (!onFoot && garageDoor)   // GTA Online: driving into the garage entrance area
                inside = NB(N<int>(N_IS_ENTITY_IN_ANGLED_AREA, MyVehicle(), e.ax, e.ay, e.az, e.bx, e.by, e.bz, e.w, 0, 1, 0)) || d < 3.5f;
            else if (onFoot) inside = std::hypot(mp.x - e.mx, mp.y - e.my) < 1.4f && std::fabs(mp.z - e.mz) < 2.5f;   // the ped stands ~1 m above the marker (1.1 m missed now and then)
            if (!inside) continue;
            // several owned units in this building: left/right picks one (GTA Online asks with a menu)
            std::vector<int> pick;
            for (int i : units) if (garageDoor ? GarageSlots(i) > 0 : (PropInterior(i) != nullptr)) pick.push_back(i);
            if (pick.empty()) { if (!garageDoor || onFoot) for (int i : units) if (GarageSlots(i) > 0) pick.push_back(i); }
            if (pick.empty()) continue;
            bool pad = UsingPad();   // on a pad the arrows are the D-pad, whose right is also INPUT_CONTEXT: LB / RB there
            int prevKey = pad ? 205 : 174, nextKey = pad ? 206 : 175;
            if ((int)pick.size() > 1) {
                if (JustPressed(prevKey)) g_unitChoice = (g_unitChoice + (int)pick.size() - 1) % (int)pick.size();
                if (JustPressed(nextKey)) g_unitChoice = (g_unitChoice + 1) % (int)pick.size();
            }
            int i = pick[g_unitChoice % pick.size()];
            std::string more = pick.size() > 1 ? std::string(pad ? "~n~~INPUT_FRONTEND_LB~ ~INPUT_FRONTEND_RB~" : "~n~~INPUT_CELLPHONE_LEFT~ ~INPUT_CELLPHONE_RIGHT~") +
                                                     " other properties here (" + std::to_string(g_unitChoice % pick.size() + 1) + "/" + std::to_string(pick.size()) + ")" : "";
            bool garageOnly = PROPS[i].type == T_GARAGE || !PropInterior(i);
            if (!onFoot) {
                Help(std::string("Press ~INPUT_CONTEXT~ to park in the garage of ~b~") + PROPS[i].name + "~s~." + more);
                if (JustPressed(51)) { EnterGarage(i, MyVehicle()); return; }
            } else if (garageDoor || garageOnly) {
                Help(std::string("Press ~INPUT_CONTEXT~ to enter the garage of ~b~") + PROPS[i].name + "~s~." + more);
                if (JustPressed(51)) { EnterGarage(i, 0); return; }
            } else {
                Help(std::string("Press ~INPUT_CONTEXT~ to enter ~b~") + PROPS[i].name + "~s~." + more);
                if (JustPressed(51)) { EnterProperty(i); return; }
            }
        }
    }
}
// the office computer (Internet.inc): sit down at the desk, the SecuroServ desktop opens; closing it stands you up
static void OpenSecuroServ(int pi);
static bool SecuroServTick(int pi, const Vec3 &mp, bool onFoot);
static bool DarnellDeskTick(int pi, const Vec3 &mp, bool onFoot);   // DarnellInc.inc
static bool DataTerminalTick(int pi, const Vec3 &mp, bool onFoot);
static void NaptResolveTick(Vec3 mp);
static void AptActsFrame();
static bool g_villaBusy();   // sitting, lying, playing... (Activities.inc)
static bool AptActsTick(Vec3 mp, bool onFoot);
static bool AptActBusy();   // an apartment activity is under way (AptActs.inc)
// Where a death in freemode respawns you (GTA Online's spawn location): the property you chose, inside it when it is a
// home with an interior. Told to LocalOnline every few seconds (it respawns you there instead of at a hospital); when the
// respawn count moves and we stand at that door, we take you in (the screen still black from the respawn).
static int g_homeRespawns = -1, g_homeSentProp = -2;
static unsigned g_homeSentAt = 0, g_homePendingUntil = 0;   // a respawn at home to take inside (until then)
static void HomeRespawnTick() {
    if (!LO().setHomeRespawn || !LO().respawnCount) return;
    int i = FindProp(g_spawnProp);
    bool inside = i >= 0 && PropInterior(i) && PROPS[i].type != T_VILLA && PROPS[i].type != T_KOSATKA;
    if (i >= 0 && (PROPS[i].type == T_KOSATKA)) i = -1;
    int rc = LO().respawnCount();
    // a respawn at home: straight in from wherever the game's death restart has put us for the moment (it moves YOU to a
    // hospital right after, and LocalOnline moves YOU back: 2026-11-23 the door check came in between and saw a hospital)
    if (g_homeRespawns >= 0 && rc != g_homeRespawns) {
        bool home = LO().lastRespawnKind ? LO().lastRespawnKind() == 2 : (i >= 0 && Dist(Pos(Me()), PropExt(i)) < 40.f);
        if (home && inside) g_homePendingUntil = (unsigned)Now() + 20000;
    }
    g_homeRespawns = rc;
    if (g_homePendingUntil && (unsigned)Now() < g_homePendingUntil && i >= 0 && inside && !Dead(Me())) {
        g_homePendingUntil = 0;
        g_inside = -1;
        Log("respawn: into %s", PROPS[i].name);
        g_noWalkIn = true;
        EnterProperty(i);
        return;
    }
    if (g_homePendingUntil && (unsigned)Now() >= g_homePendingUntil) g_homePendingUntil = 0;
    if ((unsigned)Now() - g_homeSentAt < 3000 && g_homeSentProp == i) return;
    g_homeSentAt = (unsigned)Now(); g_homeSentProp = i;
    if (i < 0) { LO().setHomeRespawn(0.f, 0.f, 0.f, 0.f, 0); return; }
    Vec3 e = PropExt(i);
    LO().setHomeRespawn(e.x, e.y, e.z, 0.f, inside ? 1 : 0);
}
// Standing inside one of your properties without having come in by its door: the game started where you saved (the
// session restores your position), or a respawn put you inside some other way. Gori did not know you were in, so the
// door did nothing and you could not leave (2026-12-02). After 3 s in the same interior, take you in properly, like a
// respawn at home: the front door spot, the interior's sets, and the door works.
static bool InGarage();   // in one of your garages (defined with g_garProp)
static int g_adoptProp = -1, g_adoptSeen = 0;
static unsigned g_adoptAt = 0;
static bool AdoptInsideTick(Vec3 mp, bool onFoot) {
    if ((unsigned)Now() - g_adoptAt < 1000) return false;
    g_adoptAt = (unsigned)Now();
    int me = Me();
    int in = onFoot && !g_menuOpen && !InGarage() && !Dead(me) && !NB(N<int>(N_IS_SCREEN_FADED_OUT)) && !NB(N<int>(N_IS_SCREEN_FADING_OUT))
             ? N<int>(N_GET_INTERIOR_FROM_ENTITY, me) : 0;
    int found = -1;
    if (in) for (auto &o : g_props) {
        int i = FindProp(o);
        if (i < 0 || PROPS[i].type == T_VILLA || PROPS[i].type == T_KOSATKA) continue;
        const InteriorDef *d = PropInterior(i);
        if (!d || Dist(mp, V3(d->x, d->y, d->z)) > 80.f) continue;
        if (N<int>(N_GET_INTERIOR_AT_COORDS, d->x, d->y, d->z) != in) continue;
        if (found < 0) found = i;
        if (o == g_spawnProp) { found = i; break; }   // Online's cheaper flats share one interior: your spawn location's first
    }
    if (found < 0 || found != g_adoptProp) { g_adoptProp = found; g_adoptSeen = found < 0 ? 0 : 1; return false; }
    if (++g_adoptSeen < 3) return false;
    g_adoptProp = -1; g_adoptSeen = 0;
    Log("inside %s without coming in by the door (%.1f %.1f %.1f): taken in", PROPS[found].name, mp.x, mp.y, mp.z);
    g_noWalkIn = true;
    EnterProperty(found);
    return true;
}
// The mansion, like the ones of GTA Online's last update (am_mp_smpl_interior_int): the house and its grounds are areas; on the terrace
// one is still "in" and holding the key leaves at once; past the edge of the grounds one is out, wherever one jumped from, without a door.
static int VillaZone(const Vec3 &p) {      // 0 outside, 1 the house, 2 the terrace and the pool (down to its bottom)
    float y = p.x - ISLAND_VILLADOOR[0], x = std::fabs(p.y - ISLAND_VILLADOOR[1]), z = p.z - ISLAND_VILLADOOR[2];      // y: from the front door towards the sea
    if (z < -5.f || z > 14.f) return 0; if (x < 17.6f && y > 0.9f && y < 17.2f) return 1; return x < 25.f && y >= 17.2f && y < 36.5f ? 2 : 0;
}
static bool g_garTransit() { return NB(N<int>(N_IS_SCREEN_FADED_OUT)) || NB(N<int>(N_IS_SCREEN_FADING_OUT)); }
static bool VillaPerimeter(const Vec3 &mp, bool onFoot) {      // true: nothing else to do inside this frame
    static int held = 0, since = 0; int zone = VillaZone(mp), now = Now(); if (zone) since = now;
    if (!zone) { if (now - since < 400 || g_garTransit()) return false; Log("mansion: out past the grounds (%.1f %.1f %.1f)", mp.x, mp.y, mp.z); g_inside = -1; return true; }
    if (zone != 2 || !onFoot || g_menuOpen || g_helpFrame >= N<int>(N_GET_FRAME_COUNT) - 1 || g_villaBusy()) { held = 0; return false; }
    if (NB(N<int>(N_IS_CONTROL_PRESSED, 0, 51))) { if (!held) held = now; float k = std::min(1.f, (now - held) / 1200.f); Rect(.5f, .93f, .154f, .02f, 0, 0, 0, 180); Rect(.425f + .075f * k, .93f, .15f * k, .012f, 93, 182, 229, 255); if (k >= 1) { held = 0; Log("mansion: quick exit"); ExitProperty(); return true; } } else held = 0;
    static int help = -99999, from = 0; if (now - help > 60000) { help = now; from = now; } if (now - from < 6000) { Help("Hold ~INPUT_CONTEXT~ to leave the mansion."); g_helpFrame = -9; }
    return false;
}
static unsigned g_propTicks = 0, g_propTickAt = 0;   // PropertiesTick runs and the last one (doorwhy)
static void PropertiesTick() {
    ++g_propTicks; g_propTickAt = (unsigned)Now();
    int me = Me(); Vec3 mp = Pos(me);
    HomeRespawnTick();
    NaptResolveTick(mp);
    AptActsFrame();
    bool onFoot = !InAnyVehicle();
    if (g_inside >= 0) {
        const InteriorDef *d = PropInterior(g_inside);
        Vec3 ex = V3(d->x, d->y, d->z);
        if (Dist(mp, ex) > 250.f) { g_inside = -1; return; }   // left by fast travel, death...
        if (PROPS[g_inside].type == T_VILLA && VillaPerimeter(mp, onFoot)) return;
        Vec3 da; float dh;
        bool onlineDoor = OnlinePoint(g_inside, 1, da, dh);
        // the front door first: an activity spot near it (a sofa, the TV...) used to take its prompt, and E did nothing at
        // the door now and then (2026-11-23)
        if (onlineDoor && onFoot && !g_menuOpen && !AptActBusy() && InOnlineExitArea(g_inside, me)) {
            bool gar = GarageSlots(g_inside) > 0;
            Help(std::string("Press ~INPUT_CONTEXT~ to exit to the street.") + (gar ? GARAGE_HELP : ""));
            // read the press even while something holds INPUT_CONTEXT (like the garage key): the door has to work
            bool e = JustPressed(51), eHeld = !e && NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 0, 51));
            if (e || eHeld) { Log("door: E%s, out to the street", eHeld ? " (control held by the game)" : ""); ExitProperty(); return; }
            if (gar && GarageKeyPressed()) { int pi = g_inside; g_inside = -1; EnterGarage(pi, 0); return; }
            return;
        }
        if (AptActsTick(mp, onFoot)) return;                     // the apartment's activities (AptActs.inc)
        if (onlineDoor) return;   // GTA Online: walk to the front door to leave
        if (!std::strcmp(PROPS[g_inside].interior, "office_mhc") && SecuroServTick(g_inside, mp, onFoot)) return;
        if (PROPS[g_inside].type == T_GARMENT && DarnellDeskTick(g_inside, mp, onFoot)) return;
        if (PROPS[g_inside].type == T_DATACENTER && DataTerminalTick(g_inside, mp, onFoot)) return;
        float de = Dist(mp, ex);
        if (de < 30.f) Marker(ex, 240, 200, 80);
        if (de < 1.5f && onFoot && !g_menuOpen) {
            bool gar = GarageSlots(g_inside) > 0;   // the lift: down to the street or to the garage
            Help(std::string("Press ~INPUT_CONTEXT~ to leave.") + (gar ? GARAGE_HELP : ""));
            if (JustPressed(51)) ExitProperty();
            else if (gar && GarageKeyPressed()) { int pi = g_inside; g_inside = -1; EnterGarage(pi, 0); }
        }
        return;
    }
    if (onFoot && MapPack() && VillaZone(mp) == 1 && !g_garTransit()) for (auto &o : g_props) { int i = FindProp(o); if (i >= 0 && PROPS[i].type == T_VILLA) { g_inside = i; Log("mansion: in"); return; } }   // over the terrace, through a window...: at home all the same
    if (AdoptInsideTick(mp, onFoot)) return;
    OnlineBuildingsTick(mp, onFoot);
    for (auto &o : g_props) {
        int i = FindProp(o);
        if (i < 0 || PROPS[i].type == T_KOSATKA || BuildingOf(i)) continue;
        float d = Dist(mp, PROPS[i].type == T_VILLA ? PropSeed(i) : PropExt(i));
        if (d < 150.f) SnapEntrance(i);
        Vec3 e = PropExt(i);
        if (PROPS[i].type == T_VILLA && !onFoot) e = V3(ISLAND_VILLAGARAGE[0], ISLAND_VILLAGARAGE[1], ISLAND_VILLAGARAGE[2]);
        if (PROPS[i].type == T_DATACENTER && !onFoot) e = V3(DC_GARAGE_ENTRANCE[0], DC_GARAGE_ENTRANCE[1], DC_GARAGE_ENTRANCE[2]);   // the garage has its own door
        if (!onFoot && !std::strcmp(PROPS[i].interior, "office_mhc")) e = V3(MHC_GARAGE_ENTRANCE[0], MHC_GARAGE_ENTRANCE[1], MHC_GARAGE_ENTRANCE[2]);   // the office garage's door on the north street
        d = Dist(mp, e);
        if (d < 40.f) Marker(e, 93, 182, 229);
        if (d < (onFoot ? 1.6f : 3.0f) && !g_menuOpen) {
            if (!onFoot) {
                int vcls = N<int>(N_GET_VEHICLE_CLASS, MyVehicle());
                if (PROPS[i].type == T_HANGAR && (vcls == 15 || vcls == 16)) { Help(std::string("Press ~INPUT_CONTEXT~ to store this aircraft in ~b~") + PROPS[i].name + "~s~."); if (JustPressed(51)) { StoreAircraft(i, MyVehicle()); return; } }
                else if (GarageSlots(i) > 0) { Help(std::string("Press ~INPUT_CONTEXT~ to park in the garage of ~b~") + PROPS[i].name + "~s~."); if (JustPressed(51)) { EnterGarage(i, MyVehicle()); return; } }
                else Help("Get out of the vehicle to enter.");
            } else {
                Help(std::string("Press ~INPUT_CONTEXT~ to enter ~b~") + PROPS[i].name + "~s~.");
                if (JustPressed(51)) { EnterProperty(i); return; }
            }
        }
    }
}

// ---------------------------------------------------------------- Property garages (each property type uses its GTA Online garage)
// Slots are in each interior's local frame (found from the interiors' collision by IslandBuilder/tools_slots.py).
struct GSlot { float x, y, z, h; };
struct GLayout { const GSlot *slots; int n; float sx, sy, sz, sh; const char *sets; };
struct GInst { float x, y, z, yaw; const char *ipl; const char *sets; };
static const GSlot SL_10CAR[] = {{-5.0f, -9.0f, 0.6f, 270.f}, {-5.0f, -4.2f, 0.6f, 270.f}, {-5.0f, 0.6f, 0.6f, 270.f}, {-5.0f, 5.4f, 0.6f, 270.f}, {-5.0f, 10.2f, 0.6f, 270.f},
                                 {4.8f, -9.0f, 0.6f, 90.f}, {4.8f, -4.2f, 0.6f, 90.f}, {4.8f, 0.6f, 0.6f, 90.f}, {4.8f, 5.4f, 0.6f, 90.f}, {4.8f, 10.2f, 0.6f, 90.f}};
static const GSlot SL_OFFICE[] = {   // three levels joined by the car lift
    {-8.0f, -1.0f, 0.6f, 180.f}, {-7.0f, -14.5f, 0.6f, 150.f}, {-1.0f, -15.0f, 0.6f, 195.f}, {3.0f, -10.5f, 0.6f, 255.f}, {7.0f, -1.5f, 0.6f, 90.f},
    {4.5f, 3.5f, 0.6f, 150.f}, {-2.5f, -2.5f, 0.6f, 0.f}, {7.0f, -8.5f, 0.6f, 75.f}, {0.5f, 5.0f, 0.6f, 180.f},
    {-10.0f, -13.5f, 5.9f, 180.f}, {-2.5f, -2.0f, 5.9f, 270.f}, {-2.5f, 1.0f, 5.9f, 270.f}, {-2.5f, 4.0f, 5.9f, 270.f}, {-1.0f, -15.0f, 5.9f, 195.f},
    {3.0f, -10.5f, 5.9f, 255.f}, {-6.0f, -15.0f, 5.9f, 165.f}, {7.5f, 1.0f, 5.9f, 150.f}, {7.0f, -8.5f, 5.9f, 75.f},
    {-10.0f, -13.5f, 11.3f, 180.f}, {-2.5f, -2.0f, 11.3f, 270.f}};
static const GSlot SL_AGENCY[] = {
    {-9.5f, -15.5f, 0.6f, 270.f}, {-9.5f, -12.5f, 0.6f, 270.f}, {-9.5f, -7.0f, 0.6f, 270.f}, {-9.5f, -4.0f, 0.6f, 270.f}, {4.5f, -11.5f, 0.6f, 90.f},
    {-9.5f, 1.0f, 0.6f, 270.f}, {4.5f, -7.0f, 0.6f, 90.f}, {4.5f, -4.0f, 0.6f, 90.f}, {-3.0f, 5.0f, 0.6f, 180.f}, {4.5f, 1.0f, 0.6f, 90.f},
    {-9.5f, -15.5f, 5.0f, 270.f}, {-9.5f, -12.5f, 5.0f, 270.f}, {-9.5f, -7.0f, 5.0f, 270.f}, {-9.5f, -4.0f, 5.0f, 270.f}, {4.5f, -11.5f, 5.0f, 90.f},
    {-9.5f, 1.0f, 5.0f, 270.f}, {4.5f, -7.0f, 5.0f, 90.f}, {4.5f, -4.0f, 5.0f, 90.f}, {-3.0f, 5.0f, 5.0f, 180.f}, {4.5f, 1.0f, 5.0f, 90.f}};
static const GSlot SL_MANSION[] = {
    {-7.5f, -26.0f, 0.6f, 270.f}, {8.0f, -25.0f, 0.6f, 0.f}, {-7.5f, -11.0f, 0.6f, 270.f}, {-3.5f, -4.0f, 0.6f, 0.f}, {5.5f, -5.0f, 0.6f, 90.f},
    {-7.5f, 5.5f, 0.6f, 270.f}, {5.5f, -2.0f, 0.6f, 90.f}, {5.5f, 1.0f, 0.6f, 90.f}, {-7.5f, 20.0f, 0.6f, 270.f}, {-7.5f, 23.0f, 0.6f, 270.f},
    {-7.5f, 26.0f, 0.6f, 270.f}, {2.5f, 33.5f, 0.6f, 180.f},
    {-7.5f, -26.0f, 5.0f, 270.f}, {8.0f, -25.0f, 5.0f, 0.f}, {-7.5f, -11.0f, 5.0f, 270.f}, {12.0f, -20.0f, 5.0f, 90.f}, {-3.5f, -4.0f, 5.0f, 0.f},
    {5.5f, -5.0f, 5.0f, 90.f}, {-7.5f, 5.5f, 5.0f, 270.f}, {5.5f, -2.0f, 5.0f, 90.f}};
static const GSlot SL_CLUB[] = {
    {-14.0f, 11.0f, -2.6f, 270.f}, {-14.0f, 14.0f, -2.6f, 270.f}, {-14.0f, 17.0f, -2.6f, 270.f}, {-14.0f, 20.0f, -2.6f, 270.f}, {-14.0f, 23.0f, -2.6f, 270.f},
    {-14.0f, 26.0f, -2.6f, 270.f}, {6.0f, 34.5f, -2.6f, 180.f}, {9.0f, 34.5f, -2.6f, 180.f}, {1.0f, 11.5f, -2.6f, 15.f}, {8.5f, 12.0f, -2.6f, 15.f}};
static const GSlot SL_CASINO[] = {
    {-11.0f, -7.5f, 0.6f, 0.f}, {-8.0f, -7.5f, 0.6f, 0.f}, {-5.0f, -7.5f, 0.6f, 0.f}, {-2.0f, -7.5f, 0.6f, 0.f}, {2.5f, -7.5f, 0.6f, 0.f},
    {5.5f, -7.5f, 0.6f, 0.f}, {8.5f, -7.5f, 0.6f, 0.f}, {11.5f, -7.5f, 0.6f, 0.f}, {14.5f, -7.5f, 0.6f, 0.f}, {17.5f, -7.5f, 0.6f, 0.f}};
static const GSlot SL_HANGAR[] = {
    {-28.f, 14.f, 1.1f, 0.f}, {-14.f, 14.f, 1.1f, 0.f}, {0.f, 14.f, 1.1f, 0.f}, {14.f, 14.f, 1.1f, 0.f}, {27.f, 14.f, 1.1f, 0.f},
    {-28.f, -14.f, 1.1f, 0.f}, {-14.f, -14.f, 1.1f, 0.f}, {14.f, -14.f, 1.1f, 0.f}, {27.f, -14.f, 1.1f, 0.f},
    {-28.f, -28.f, 1.1f, 0.f}, {-14.f, -28.f, 1.1f, 0.f}, {0.f, -28.f, 1.1f, 0.f}, {14.f, -28.f, 1.1f, 0.f}, {27.f, -28.f, 1.1f, 0.f},
    {-12.f, 30.f, 1.1f, 0.f}, {8.f, 30.f, 1.1f, 0.f}, {-12.f, 46.f, 1.1f, 0.f}, {8.f, 46.f, 1.1f, 0.f}, {-28.f, 0.f, 1.1f, 0.f}, {27.f, 0.f, 1.1f, 0.f}};
static const GSlot SL_VILLA[] = {
    {0.f, 0.f, 0.75f, 90.f},
    {-10.5f, 7.4f, 0.6f, 180.f}, {-3.5f, 7.4f, 0.6f, 180.f}, {3.5f, 7.4f, 0.6f, 180.f}, {10.5f, 7.4f, 0.6f, 180.f},
    {-3.5f, -7.4f, 0.6f, 0.f}, {3.5f, -7.4f, 0.6f, 0.f}, {10.5f, -7.4f, 0.6f, 0.f}};
#define NSL(a) (int)(sizeof(a) / sizeof(a[0]))
static const GLayout GL_10CAR = {SL_10CAR, NSL(SL_10CAR), 0.f, 12.8f, 1.0f, 180.f, ""};
static const GLayout GL_OFFICE = {SL_OFFICE, NSL(SL_OFFICE), 1.0f, -5.0f, 1.0f, 0.f, ""};
static const GLayout GL_AGENCY = {SL_AGENCY, NSL(SL_AGENCY), -2.5f, -10.0f, 1.0f, 0.f, "entity_set_workshop_wall;entity_set_workshop_lights;entity_set_wallpaper_01;entity_set_art_1;entity_set_tints:1"};
static const GLayout GL_MANSION = {SL_MANSION, NSL(SL_MANSION), 0.5f, -15.0f, 1.0f, 0.f, ""};
static const GLayout GL_CLUB = {SL_CLUB, NSL(SL_CLUB), -6.0f, 20.0f, -2.2f, 0.f, "int02_ba_storage_blocker"};
static const GLayout GL_CASINO = {SL_CASINO, NSL(SL_CASINO), 0.f, 10.0f, 1.0f, 180.f, ""};
static const GLayout GL_HANGAR = {SL_HANGAR, NSL(SL_HANGAR), 0.f, 0.f, 1.5f, 0.f, ""};
static const GLayout GL_VILLA = {SL_VILLA, NSL(SL_VILLA), -12.5f, 0.f, 1.0f, 270.f, ""};      // no MLO: our own geometry (IslandBuilder VillaGarage.cs)
static const float GAR_O[3] = {228.61f, -992.05f, -100.0f};    // the classic 10-car garage

// garage of property pi, floor (page) p: layout, placement, vehicles per page and number of pages
static std::string OfficeGarageSets(int pi, int floor, std::vector<std::string> &unsets);
static bool GarageOf(int pi, int page, const GLayout *&L, GInst &I, int &per, int &pages, std::string &key) {
    const PropDef &p = PROPS[pi];
    key = p.name; pages = 1;
    std::string n = p.name;
    switch (p.type) {
    case T_OFFICE: {
        if (n == "Mile High Club Office") {   // Rockstar's office garage (imp_impexp_int_01) on three floors under the tower, like every office
            static std::string msets[3];
            int f = std::min(page, 2);
            msets[f] = OfficeGarageSets(pi, f, g_unsets);
            L = &GL_OFFICE; I = {MHC_GARAGE[f][0], MHC_GARAGE[f][1], MHC_GARAGE[f][2], MHC_GARAGE[f][3], MHC_GARAGE_IPL[f], msets[f].c_str()};
            per = 20; pages = 3; return true;
        }
        static const char *pre[4] = {"imp_dt1_11_cargarage_", "imp_dt1_02_cargarage_", "imp_sm_13_cargarage_", "imp_sm_15_cargarage_"};
        static const float pos[4][3][4] = {
            {{-84.219f, -823.085f, 221.f, -70.f}, {-69.863f, -824.75f, 221.f, 200.f}, {-80.432f, -813.254f, 221.f, 20.f}},
            {{-191.013f, -579.143f, 135.f, 263.8f}, {-117.499f, -568.113f, 135.f, 249.f}, {-136.078f, -630.185f, 135.f, 9.f}},
            {{-1581.112f, -567.245f, 85.5f, -36.1f}, {-1568.739f, -562.046f, 85.5f, 53.9f}, {-1563.557f, -574.431f, 85.5f, 143.9f}},
            {{-1388.84f, -478.74f, 56.1f, 261.3f}, {-1388.86f, -478.757f, 48.1f, 261.3f}, {-1374.682f, -474.359f, 56.1f, 81.1f}}};
        int b = n.find("Maze Bank West") == 0 ? 3 : n.find("Arcadius") == 0 ? 1 : n.find("Lombank") == 0 ? 2 : 0;
        static std::string ipl[3], sets[3];
        int f = std::min(page, 2);
        ipl[f] = std::string(pre[b]) + (char)('a' + f);
        sets[f] = OfficeGarageSets(pi, f, g_unsets);
        L = &GL_OFFICE; I = {pos[b][f][0], pos[b][f][1], pos[b][f][2], pos[b][f][3], ipl[f].c_str(), sets[f].c_str()};
        per = 20; pages = 3; return true;
    }
    case T_DATACENTER: L = &GL_OFFICE; I = {DC_GARAGE[0], DC_GARAGE[1], DC_GARAGE[2], DC_GARAGE[3], DC_GARAGE_IPL, "garage_decor_03;lighting_option03;numbering_style05_n1"}; per = 20; return true;
    case T_AGENCY: L = &GL_AGENCY; I = {-1070.f, -70.f, -100.f, 0.f, "sf_int_placement_sec_interior_2_dlc_garage_sec_milo_", ""}; per = 20; return true;
    case T_NIGHTCLUB: {
        static std::string sets;
        sets = "int02_ba_floor0" + std::to_string(std::min(page, 3) + 2);
        L = &GL_CLUB; I = {-1505.782f, -3012.587f, -80.f, 0.f, "ba_int_placement_ba_interior_1_dlc_int_02_ba_milo_", sets.c_str()}; per = 10; pages = 2; return true;
    }
    case T_PENTHOUSE: L = &GL_CASINO; I = {1295.f, 230.f, -50.f, 0.f, "vw_casino_garage", ""}; per = 10; return true;
    case T_MANSION: {
        const char *in = p.interior;
        if (!std::strcmp(in, "mansion1")) I = {548.696f, 766.887f, 186.076f, 51.7f, "m25_2_ch2_04_mansion_interior_c", ""};
        else if (!std::strcmp(in, "mansion2")) I = {-1679.877f, 493.596f, 112.935f, -17.8f, "m25_2_ch1_06e_mansion_interior_b", ""};
        else I = {-2568.934f, 1920.203f, 151.09f, 84.1f, "m25_2_ch1_09_mansion_interior_c", ""};
        L = &GL_MANSION; per = 20; return true;
    }
    case T_VILLA: L = &GL_VILLA; I = {ISLAND_GARINT[0], ISLAND_GARINT[1], ISLAND_GARINT[2], 0.f, "", ""}; per = 8; return true;
    case T_HANGAR: L = &GL_HANGAR; I = {-1266.802f, -3014.837f, -50.f, 0.f, "", ""}; per = 20; key = "@air"; return true;
    default: {
        int cap = GarageSlots(pi);
        if (cap <= 0) return false;
        L = &GL_10CAR; I = {GAR_O[0], GAR_O[1], GAR_O[2], 0.f, "", ""}; per = 10; pages = (cap + 9) / 10; return true;
    }
    }
}
static Vec3 GLocal(const GInst &I, float lx, float ly, float lz) {
    float r = I.yaw * 3.14159265f / 180.f, c = std::cos(r), s = std::sin(r);
    return V3(I.x + lx * c - ly * s, I.y + lx * s + ly * c, I.z + lz);
}
static const int GARMAX = 20;
static int g_garProp = -1, g_garPage = 0, g_garCar[GARMAX] = {0}, g_garIdx[GARMAX] = {0};
static bool InGarage() { return g_garProp >= 0; }
static Vec3 g_garSpawn = {};
static void ClearGarageCars(int keep) { for (int k = 0; k < GARMAX; ++k) { if (g_garCar[k] && g_garCar[k] != keep) DeleteEntity(g_garCar[k]); g_garCar[k] = 0; } }
static std::string ModelNameOf(int v) {
    uint32_t h = (uint32_t)N<int>(N_GET_ENTITY_MODEL, v);
    auto it = g_catByHash.find(h);
    if (it != g_catByHash.end()) return g_cat[it->second].model;
    char hex[16]; std::snprintf(hex, sizeof hex, "0x%08X", h);
    return hex;
}
// Drives a vehicle into the garage of property pi: your personal vehicle goes home, any other car takes a free slot
static bool StoreVehicleIn(int pi, int v) {
    std::string prop = PROPS[pi].name;
    int cls = N<int>(N_GET_VEHICLE_CLASS, v), cap = GarageSlots(pi);
    std::string full = "~r~This garage is full~s~ (" + std::to_string(cap) + " vehicles).";
    if (AirOrSea(cls)) { Notify("~r~Aircraft and boats can't go in a garage."); return false; }
    if (v == g_personal && g_personalIdx >= 0) {
        SyncPersonal();
        GVeh &g = g_garage[g_personalIdx];
        if (g.prop != prop) {
            if (CountIn(prop) >= cap) { Notify(full); return false; }
            g.prop = prop;
        }
        RemoveBlip(g_personalBlip);
        g_personal = 0;
    } else {
        if (CountIn(prop) >= cap) { Notify(full + " Sell one in the Vehicles menu."); return false; }
        GVeh g; g.prop = prop; g.model = ModelNameOf(v); g.plate = PlateOf(v); g.data = CaptureVehicle(v);
        g_garage.push_back(g);
        GiveRP(100, "vehicle stored");
        Notify("~g~" + CarName(g.model) + "~s~ stored in your garage.");
    }
    Save();
    return true;
}
// Loads the garage interior of property pi (floor page) and parks its vehicles in it; the player appears at the spawn point
static int SpawnGarage(int pi, int page, bool movePlayer) {
    const GLayout *L; GInst I; int per, pages; std::string key;
    if (!GarageOf(pi, page, L, I, per, pages, key)) return 0;
    int me = Me();
    ClearGarageCars(0);
    Vec3 sp = GLocal(I, L->sx, L->sy, L->sz);
    InteriorDef d = {"garage", sp.x, sp.y, sp.z, 0.f, I.ipl, ""};
    std::string sets = std::string(L->sets) + (L->sets[0] && I.sets[0] ? ";" : "") + I.sets;
    d.sets = sets.c_str();
    if (movePlayer) { N(N_SET_ENTITY_COORDS, me, sp.x, sp.y, sp.z, 0, 0, 0, 0); N(N_FREEZE_ENTITY_POSITION, me, 1); }
    int id = L == &GL_VILLA ? 0 : LoadInterior(d);
    for (int i = 0; id && i < 80 && !NB(N<int>(N_IS_INTERIOR_READY, id)); ++i) Wait(50);
    N(N_REQUEST_COLLISION_AT_COORD, sp.x, sp.y, sp.z);
    Wait(300);
    int k = 0, seen = 0, total = 0;
    for (int i = 0; i < (int)g_garage.size(); ++i) {
        if (g_garage[i].prop != key || (i == g_personalIdx && Exists(g_personal))) continue;
        if (key == "@air") { const CatCar *c = FindCar(g_garage[i].model); if (c && c->cls == 14) continue; }   // boats stay at the marina
        total++;
        if (seen++ < page * per || k >= std::min(per, std::min(L->n, GARMAX))) continue;
        const GSlot &s = L->slots[k];
        Vec3 p = GLocal(I, s.x, s.y, s.z);
        int v = SpawnOwned(i, p, s.h + I.yaw);
        if (v) { N<int>(N_SET_VEHICLE_ON_GROUND_PROPERLY, v, 5.0f); N(N_SET_VEHICLE_ENGINE_ON, v, 0, 1, 1); if (L == &GL_VILLA && k == 0) N(N_FREEZE_ENTITY_POSITION, v, 1); g_garCar[k] = v; g_garIdx[k] = i; k++; }
    }
    if (movePlayer) { N(N_SET_ENTITY_HEADING, me, L->sh + I.yaw); N(N_FREEZE_ENTITY_POSITION, me, 0); }
    g_garProp = pi; g_garPage = page; g_garSpawn = sp;
    Log("garage %s page %d: %d/%d vehicles (interior %d)", PROPS[pi].name, page, k, total, id);
    return k;
}
static void EnterGarage(int pi, int veh, int page) {
    int me = Me();
    if (veh) CutsceneDriveIn(pi, veh);
    else if (g_inside < 0 && g_garProp < 0) CutsceneWalkToGarage(pi);
    N(N_DO_SCREEN_FADE_OUT, 400);
    Wait(450);
    if (veh) {
        if (!StoreVehicleIn(pi, veh)) { N(N_DO_SCREEN_FADE_IN, 300); return; }
        N(N_CLEAR_PED_TASKS_IMMEDIATELY, me);
        N(N_SET_ENTITY_AS_MISSION_ENTITY, veh, 1, 1);
        N(N_DELETE_VEHICLE, &veh);
        // a stored car shows up on the floor where it landed
        const GLayout *L; GInst I; int per = 10, pages = 1; std::string key;
        if (GarageOf(pi, 0, L, I, per, pages, key)) page = std::min(pages - 1, std::max(0, (CountIn(PROPS[pi].name) - 1) / per));
    }
    int k = SpawnGarage(pi, page, true);
    Wait(200);
    N(N_DO_SCREEN_FADE_IN, 500);
    const GLayout *L; GInst I; int per = 10, pages = 1; std::string key;
    GarageOf(pi, page, L, I, per, pages, key);
    Notify(std::string("~b~") + PROPS[pi].name + "~s~ garage" + (pages > 1 ? " floor " + std::to_string(page + 1) : "") + ": " + std::to_string(k) +
           " vehicles. Get in one and drive off to leave with it.");
}
static void LeaveGarageOnFoot(bool toInterior) {
    int pi = g_garProp;
    ClearGarageCars(0);
    g_garProp = -1;
    if (toInterior) EnterProperty(pi); else CutsceneGarageWalkOut(pi);
}
static void DriveOut(int k) {
    int v = g_garCar[k], idx = g_garIdx[k], pi = g_garProp;
    bool air = PROPS[pi].type == T_HANGAR;
    N(N_DO_SCREEN_FADE_OUT, 400);
    Wait(450);
    if (Exists(g_personal) && g_personal != v) { if (SyncPersonal()) Save(); RemoveBlip(g_personalBlip); N(N_SET_ENTITY_AS_MISSION_ENTITY, g_personal, 1, 1); N(N_DELETE_VEHICLE, &g_personal); }
    g_garCar[k] = 0;
    ClearGarageCars(0);
    g_garProp = -1;
    if (g_inside == pi) g_inside = -1;
    N(N_FREEZE_ENTITY_POSITION, v, 0);
    MakePersonal(v, idx);
    Vec3 e = PropExt(pi); float h = PROPS[pi].h;
    const OBuilding *ob = BuildingOf(pi);
    if (ob) { CutsceneDriveOut(pi, v); return; }   // GTA Online's garage exit
    else if (PROPS[pi].type == T_VILLA) { e = V3(ISLAND_VILLACAR[0], ISLAND_VILLACAR[1], ISLAND_VILLACAR[2]); h = ISLAND_VILLACAR[3]; }
    else if (PROPS[pi].type == T_DATACENTER) { e = V3(DC_GARAGE_ENTRANCE[0], DC_GARAGE_ENTRANCE[1], DC_GARAGE_ENTRANCE[2]); h = DC_GARAGE_ENTRANCE[3]; }
    else if (!std::strcmp(PROPS[pi].interior, "office_mhc")) { e = V3(MHC_GARAGE_ENTRANCE[0], MHC_GARAGE_ENTRANCE[1], MHC_GARAGE_ENTRANCE[2]); h = MHC_GARAGE_ENTRANCE[3]; }
    else if (air) { float r = h * 3.14159265f / 180.f; e = V3(e.x - std::sin(r) * 25.f, e.y + std::cos(r) * 25.f, e.z); }   // out on the apron
    else { Vec3 out{}; float oh = h; if (NB(N<int>(N_GET_CLOSEST_VEHICLE_NODE_WITH_HEADING, e.x, e.y, e.z, &out, &oh, 1, 3.0f, 0.0f)) && Dist(out, e) < 70.f) { e = out; h = oh; } }
    N(N_SET_ENTITY_COORDS, v, e.x, e.y, e.z + (air ? 1.5f : 0.5f), 0, 0, 0, 0);
    N(N_SET_ENTITY_HEADING, v, h);
    N(N_REQUEST_COLLISION_AT_COORD, e.x, e.y, e.z);
    Wait(500);
    N<int>(N_SET_VEHICLE_ON_GROUND_PROPERLY, v, 5.0f);
    N(N_SET_VEHICLE_ENGINE_ON, v, 1, 1, 0);
    Wait(200);
    N(N_DO_SCREEN_FADE_IN, 500);
}
// flying (or taxiing) into your hangar: the aircraft is parked inside with the rest, like Online
static void StoreAircraft(int pi, int v) {
    N(N_DO_SCREEN_FADE_OUT, 400);
    Wait(450);
    if (v == g_personal && g_personalIdx >= 0) { SyncPersonal(); g_garage[g_personalIdx].prop = "@air"; RemoveBlip(g_personalBlip); g_personal = 0; }
    else { GVeh g; g.prop = "@air"; g.model = ModelNameOf(v); g.plate = PlateOf(v); g.data = CaptureVehicle(v); g_garage.push_back(g); GiveRP(100, "aircraft stored"); }
    Save();
    N(N_CLEAR_PED_TASKS_IMMEDIATELY, Me());
    N(N_SET_ENTITY_AS_MISSION_ENTITY, v, 1, 1);
    N(N_DELETE_VEHICLE, &v);
    N(N_DO_SCREEN_FADE_IN, 300);
    EnterProperty(pi);
}
static void OpenGarageMenu();
static void GarageTick() {
    if (g_garProp < 0) return;
    int me = Me(); Vec3 mp = Pos(me);
    if (PROPS[g_garProp].type == T_VILLA && Exists(g_garCar[0]) && MyVehicle() != g_garCar[0]) N(N_SET_ENTITY_HEADING, g_garCar[0], std::fmod(Now() / 50.f, 360.f));
    if (Dist(mp, g_garSpawn) > 120.f || Dead(me)) { ClearGarageCars(0); g_garProp = -1; return; }
    int v = MyVehicle();
    if (v) {
        for (int k = 0; k < GARMAX; ++k) if (g_garCar[k] && g_garCar[k] == v) {
            static int movingSince = 0;
            bool moving = N<float>(N_GET_ENTITY_SPEED, v) > 2.0f;
            if (!moving) movingSince = 0; else if (!movingSince) movingSince = Now();
            if ((moving && Now() - movingSince > 700) || JustPressed(51)) { movingSince = 0; DriveOut(k); return; }
            Help("Drive off (or press ~INPUT_CONTEXT~) to leave with this vehicle.");
        }
        return;
    }
    if (PROPS[g_garProp].type == T_HANGAR) return;     // the hangar's own exit is the property exit
    if (Dist(mp, g_garSpawn) < 25.f) Marker(g_garSpawn, 93, 182, 229);
    if (g_menuOpen) return;
    if (Dist(mp, g_garSpawn) < 1.5f) {
        Help("Press ~INPUT_CONTEXT~ for the garage elevator.");
        if (JustPressed(51)) OpenGarageMenu();
    }
}

// ---------------------------------------------------------------- Businesses
struct BizInfo { uint8_t type; const char *product; int fullValue; int fillMinutes; const char *vehicle; };
static const BizInfo BIZ[] = {
    {T_METH, "Meth", 357000, 90, "speedo"}, {T_WEED, "Weed", 252000, 75, "rumpo"}, {T_COKE, "Cocaine", 504000, 100, "mule"},
    {T_CASH, "Counterfeit Cash", 294000, 80, "boxville"}, {T_DOCS, "Forged Documents", 162000, 60, "speedo"},
    {T_BUNKER, "Weapons", 1050000, 120, "mule"}, {T_DATACENTER, "Encrypted Data", 640000, 110, "pony"},
};
static const BizInfo *ProductionOf(int type) { for (const BizInfo &b : BIZ) if (b.type == type) return &b; return nullptr; }
static const int SUPPLY_COST = 75000;
static int CargoMax(int type) { return type == T_VEHWARE ? 10 : 50; }
static int CargoValue(int type) { return type == T_OFFICE ? 22000 : type == T_HANGAR ? 10000 : 90000; }
static bool IsCargo(int type) { return type == T_OFFICE || type == T_HANGAR || type == T_VEHWARE || type == T_WAREHOUSE; }
// Special Cargo warehouses (GTA Online): 16 / 42 / 111 crates; a sale pays per crate more the more crates go at once
static int CargoMaxP(int pi) {
    if (PROPS[pi].type != T_WAREHOUSE) return CargoMax(PROPS[pi].type);
    std::string in = PROPS[pi].interior; return in == "whs_s" ? 16 : in == "whs_m" ? 42 : 111;
}
static int CrateValue(int n) {   // GTA Online's price per crate for a sale of n crates
    static const int T[][2] = {{1, 10000}, {2, 11000}, {3, 12000}, {5, 13000}, {7, 14000}, {9, 15000}, {14, 16000}, {19, 17000}, {24, 17500},
                               {29, 18000}, {34, 18500}, {39, 19000}, {44, 19500}, {1000, 20000}};
    for (auto &t : T) if (n <= t[0]) return t[1];
    return 20000;
}
static int CargoTotal(int pi, int n) {   // what n units sell for
    int type = PROPS[pi].type;
    return type == T_WAREHOUSE ? n * CrateValue(n) : type == T_VEHWARE ? CargoValue(type) : n * CargoValue(type);
}
static void SafeIncome(int type, int &perDay, int &cap) {
    perDay = type == T_NIGHTCLUB ? 30000 : type == T_ARCADE ? 5000 : type == T_AGENCY ? 20000 : type == T_AUTOSHOP ? 8000 : type == T_DATACENTER ? 12000 :
             type == T_SALVAGE ? 18000 : type == T_BAIL ? 15000 : type == T_GARMENT ? 12000 : type == T_CARWASH ? 9000 : type == T_WEEDSHOP ? 11000 :
             type == T_HELITOURS ? 14000 : 0;   // the salvage yard's tow truck, the bail office's staff, the money fronts' takings
    cap = type == T_NIGHTCLUB ? 300000 : type == T_ARCADE ? 100000 : type == T_AGENCY ? 250000 : type == T_DATACENTER ? 120000 : perDay > 0 && type >= T_SALVAGE ? perDay * 10 : 80000;   // the data center's crypto wallet
}
static int g_lastMinute = 0;
static float DcSpeed(int pi);   // the data center's upgrades (Internet.inc's CUSTOM)
// the data center's staff and research (BizApps.inc, its DataNet computer like the Bunker's Disruption Logistics)
static float DcMfgShare(int pi);     // 1 all staff on production, 0.5 both, 0 research only
static float DcHackBonus(int pi);    // research unlocks: hacking contract pay multiplier
static int DcHackSeconds(int pi), DcHackWanted(int pi);
static float DcSellBonus(int pi);
static bool g_dcSellFar = false;     // "sell to Los Santos": further buyers, +50%
static void BusinessTick() {
    int now = Now();
    if (!g_lastMinute) g_lastMinute = now;
    if (now - g_lastMinute < 60000) return;
    g_lastMinute += 60000;
    g_playMin++;
    for (auto &b : g_biz) {
        int i = FindProp(b.prop);
        if (i < 0) continue;
        int type = PROPS[i].type;
        if (const BizInfo *p = ProductionOf(type)) {
            float step = 100.f / (float)p->fillMinutes * (type == T_DATACENTER ? DcSpeed(i) * DcMfgShare(i) : 1.f);
            if (b.supplies > 0.f && b.stock < 100.f) {
                b.stock = std::min(100.f, b.stock + step);
                b.supplies = std::max(0.f, b.supplies - step * 2.f);
                if (b.supplies <= 0.f) Notify(std::string("~y~") + PROPS[i].name + "~s~ has run out of supplies.");
                if (b.stock >= 100.f) Notify(std::string("~g~") + PROPS[i].name + "~s~ is full of product. Time to sell.");
            }
        }
        int perDay, cap;
        SafeIncome(type, perDay, cap);
        if (perDay && g_playMin % 48 == 0 && b.safe < cap) {
            b.safe = std::min(cap, b.safe + perDay);
            Notify(std::string("Income added to the safe of ~b~") + PROPS[i].name + "~s~: " + Money(perDay));
        }
    }
    if (g_playMin % 5 == 0) Save();
}
static void BuyProperty(int i, int price = -1) {   // price: the website's total (style and extras included)
    PayWhat what("property");
    const PropDef &p = PROPS[i];
    if (Owns(p.name)) return;
    if (!Pay(price >= 0 ? price : p.price)) return;
    g_props.push_back(p.name);
    int t = p.type;
    if (TYPES[t].business || t == T_CLUB || t == T_FACILITY) { BizState b; b.prop = p.name; if (ProductionOf(t)) b.supplies = 100.f; g_biz.push_back(b); }
    if (TYPES[t].residence && g_spawnProp.empty()) g_spawnProp = p.name;
    Save();
    RefreshPropertyBlips();
    GiveRP(1000, "property purchased");
    Shard("~g~PROPERTY PURCHASED", p.name);
}

// ---------------------------------------------------------------- Missions (jobs, sell missions, heists)
enum StepType { S_GOTO, S_PICKUP, S_STEAL, S_DELIVER, S_HOLD, S_ESCAPE, S_HACK, S_DRILL, S_PLANT, S_LOOT, S_KILL, S_CUSTOM };
#include "HeistGames.inc"   // the heists' minigames: the drill, the hack
static int g_hgTest = 0;     // hgame: 1 drill, 2 hack
struct Step {
    StepType type = S_GOTO;
    std::string text;
    Vec3 pos{};
    float radius = 6.f, heading = 0.f;
    bool snapRoad = false, snapFoot = false;   // move the target to the nearest road / walkable spot
    bool holdStill = false;                    // S_HOLD: stand there, not welding
    bool indoors = false;                      // the target is inside a building: keep it exactly there
    std::string door;                          // S_PLANT: the gate the thermal charge opens
    Vec3 doorAt{}; float doorOpen = 0.f;       // where it is, its heading when open
    int take = 0;                              // S_LOOT: what this trolley adds to the take
    std::string vehicle;                       // S_STEAL
    int enemies = 0;
    const char *enemyModel = "g_m_y_mexgoon_01", *enemyWeapon = "weapon_carbinerifle";
    int chasers = 0, wanted = 0, seconds = 0, pickups = 1;
    const char *pickupModel = "prop_box_wood02a";
    float escapeDist = 0.f;
    bool needMissionVehicle = false;
    std::string ally;                          // a ped that follows you and must survive
    std::function<void()> onStart, onDone;
    std::function<int()> tick;                 // S_CUSTOM: 1 done, -1 failed, 0 going on
};
struct Mission {
    std::string name;
    std::vector<Step> steps;
    int timeLimitMs = 0;
    std::function<void()> onSuccess, onFail;
    std::function<void()> onCleanup;   // however it ends (a door opened for it closed again)
    bool keepVehicle = false;
    int coopPay = -1;   // what each co-op member gets when it passes (-1: by its length)
    bool freemode = false;   // VIP / Club Work (Org.inc): played in the open session, everything else stays on the map
    bool corona = false; int resultCash = 0, resultRp = 0;   // started from a lobby: the results board at the end
    std::function<void()> restart;   // Online's Quick Restart on the failed board: the same job again
};
static Mission g_m;
static bool g_mActive = false, g_stepInit = false, g_enemiesUp = false, g_snapped = false;
static int g_mKills = 0;                                                        // enemies you killed (the results board)
static std::function<void(bool, const std::string &, const Mission &)> g_missionEnd;   // Corona.inc: the results
static size_t g_mStep = 0;
static int g_mEnds = 0, g_mBlip = 0, g_mVeh = 0, g_mVehBlip = 0, g_mAlly = 0, g_holdMs = 0, g_holdLast = 0, g_holding = 0, g_collected = 0;
static std::vector<int> g_mPeds, g_mCars, g_mObjs, g_mPedBlips, g_mObjBlips;
static uint32_t g_hostile = 0;
#include "Coop.inc"

static void OrgWorkStart(const std::string &name);   // Org.inc
static void OrgWorkEnd(bool passed, const std::string &name, int pay);
static void OrgWorkText(const Vec3 &p, const std::string &text);
static void HostileGroup() {
    if (g_hostile) return;
    N<int>(N_ADD_RELATIONSHIP_GROUP, "GORI_HOSTILE", &g_hostile);
    N(N_SET_RELATIONSHIP_BETWEEN_GROUPS, 5, g_hostile, Joaat("PLAYER"));
    N(N_SET_RELATIONSHIP_BETWEEN_GROUPS, 5, Joaat("PLAYER"), g_hostile);
}
static int SpawnEnemy(uint32_t model, uint32_t weapon, float x, float y, float z) {
    int ped = N<int>(N_CREATE_PED, 4, model, x, y, z, (float)Rand(360), 0, 0);
    if (!ped) return 0;
    N(N_SET_ENTITY_AS_MISSION_ENTITY, ped, 1, 1);
    N(N_GIVE_WEAPON_TO_PED, ped, weapon, 500, 0, 1);
    N(N_SET_PED_RELATIONSHIP_GROUP_HASH, ped, g_hostile);
    N(N_SET_PED_COMBAT_ABILITY, ped, 1);
    N(N_SET_PED_ACCURACY, ped, 22);
    N(N_SET_PED_COMBAT_ATTRIBUTES, ped, 46, 1);
    N(N_SET_PED_FLEE_ATTRIBUTES, ped, 0, 0);
    N(N_SET_PED_DROPS_WEAPONS_WHEN_DEAD, ped, 0);
    N(N_TASK_COMBAT_HATED_TARGETS_AROUND_PED, ped, 150.f, 0);
    int b = N<int>(N_ADD_BLIP_FOR_ENTITY, ped);
    N(N_SET_BLIP_COLOUR, b, 1);
    N(N_SET_BLIP_SCALE, b, 0.7f);
    NameBlip(b, "Enemy");
    g_mPeds.push_back(ped);
    g_mPedBlips.push_back(b);
    return ped;
}
static void SpawnEnemies(const Step &s) {
    HostileGroup();
    uint32_t pm = Joaat(s.enemyModel), wm = Joaat(s.enemyWeapon);
    if (!LoadModel(pm)) return;
    for (int i = 0; i < s.enemies; ++i) {
        float a = (float)Rand(6283) / 1000.f, r = 5.f + (float)Rand(14);
        float x = s.pos.x + std::cos(a) * r, y = s.pos.y + std::sin(a) * r, z = s.pos.z;
        Vec3 out{};
        if (NB(N<int>(N_GET_SAFE_COORD_FOR_PED, x, y, z, 1, &out, 16)) && Dist(out, s.pos) < 40.f) { x = out.x; y = out.y; z = out.z; }
        else z = GroundAt(x, y, z + 10.f, z);
        SpawnEnemy(pm, wm, x, y, z + 1.0f);
    }
    N(N_SET_MODEL_AS_NO_LONGER_NEEDED, pm);
}
static void SpawnChasers(int count) {
    HostileGroup();
    uint32_t cm = Joaat("granger"), pm = Joaat("g_m_y_mexgoon_01"), wm = Joaat("weapon_microsmg");
    if (!LoadModel(cm) || !LoadModel(pm)) return;
    int me = Me(); Vec3 p = Pos(me);
    for (int i = 0; i < count; ++i) {
        float a = (float)Rand(6283) / 1000.f;
        Vec3 out{}; float h = 0.f;
        if (!NB(N<int>(N_GET_CLOSEST_VEHICLE_NODE_WITH_HEADING, p.x + std::cos(a) * 160.f, p.y + std::sin(a) * 160.f, p.z, &out, &h, 1, 3.0f, 0.0f))) continue;
        int car = N<int>(N_CREATE_VEHICLE, cm, out.x, out.y, out.z, h, 0, 0, 0);
        if (!car) continue;
        N(N_SET_ENTITY_AS_MISSION_ENTITY, car, 1, 1);
        g_mCars.push_back(car);
        for (int seat = -1; seat <= 0; ++seat) {
            int ped = N<int>(N_CREATE_PED_INSIDE_VEHICLE, car, 4, pm, seat, 0, 0);
            if (!ped) continue;
            N(N_SET_ENTITY_AS_MISSION_ENTITY, ped, 1, 1);
            N(N_GIVE_WEAPON_TO_PED, ped, wm, 500, 0, 1);
            N(N_SET_PED_RELATIONSHIP_GROUP_HASH, ped, g_hostile);
            N(N_SET_PED_ACCURACY, ped, 15);
            if (seat == -1) N(N_TASK_VEHICLE_CHASE, ped, me); else N(N_TASK_COMBAT_PED, ped, me, 0, 16);
            N(N_SET_PED_KEEP_TASK, ped, 1);
            int b = N<int>(N_ADD_BLIP_FOR_ENTITY, ped);
            N(N_SET_BLIP_COLOUR, b, 1); N(N_SET_BLIP_SCALE, b, 0.7f);
            g_mPeds.push_back(ped); g_mPedBlips.push_back(b);
        }
    }
    N(N_SET_MODEL_AS_NO_LONGER_NEEDED, cm); N(N_SET_MODEL_AS_NO_LONGER_NEEDED, pm);
    Notify("~r~Rivals~s~ are coming for your cargo!");
}
// the heists' take (the TAKE bar) and the steps of a thermal charge and a cash trolley
static int g_mTake = 0;
static struct { int phase = 0, at = 0, prop = 0, fx = 0, drip = 0; } g_plant;     // 1 placing, 2 burning
static struct { int phase = 0, at = 0, pile = 0, from = 0; } g_loot;              // 1 intro, 2 grabbing, 3 exit
static std::vector<std::pair<int, int>> g_trolleys;                               // the mission's trolleys: step, entity (until it ends)
static bool g_alarm = false;
static void PlantClear() {
    if (g_plant.fx) { N(N_STOP_PARTICLE_FX_LOOPED, g_plant.fx, 0); g_plant.fx = 0; }
    if (g_plant.drip) { N(N_STOP_PARTICLE_FX_LOOPED, g_plant.drip, 0); g_plant.drip = 0; }
    if (g_plant.prop) DeleteEntity(g_plant.prop);
    g_plant.phase = 0;
}
static void LootClear() {
    if (g_loot.pile) DeleteEntity(g_loot.pile);
    g_loot.phase = 0;
}
static void AlarmStart(const char *name) {
    for (int i = 0; i < 40 && !NB(N<int>(N_PREPARE_ALARM, name)); ++i) Wait(50);
    N(N_START_ALARM, name, 0);
    g_alarm = true;
}
static bool GuardsNear(Vec3 at) {   // the mission's enemies still up around here
    for (int p : g_mPeds) if (Exists(p) && !Dead(p) && Dist(Pos(p), at) < 40.f) return true;
    return false;
}
static void ClearStepThings() {
    PlantClear();
    LootClear();
    RemoveBlip(g_mBlip);
    for (int &b : g_mObjBlips) RemoveBlip(b);
    g_mObjBlips.clear();
    for (int &o : g_mObjs) DeleteEntity(o);
    g_mObjs.clear();
}
static void CleanupMission() {
    if (g_hack.on) HackEnd();
    if (g_drill.on) DrillEnd();
    HgCamOff();
    if (g_m.onCleanup) g_m.onCleanup();
    g_mEnds = 0;   // its clock too
    for (auto &e : g_trolleys) DeleteEntity(e.second);
    g_trolleys.clear();
    if (g_alarm) { N(N_STOP_ALL_ALARMS, 1); g_alarm = false; }
    g_mTake = 0;
    ClearStepThings();
    for (int &b : g_mPedBlips) RemoveBlip(b);
    g_mPedBlips.clear();
    for (int &p : g_mPeds) ForgetEntity(p);
    for (int &c : g_mCars) ForgetEntity(c);
    g_mPeds.clear(); g_mCars.clear();
    RemoveBlip(g_mVehBlip);
    if (g_mVeh) {
        if (g_m.keepVehicle) ForgetEntity(g_mVeh);
        else {
            if (MyVehicle() == g_mVeh) { N(N_TASK_LEAVE_VEHICLE, Me(), g_mVeh, 0); Wait(1500); }
            DeleteEntity(g_mVeh);
        }
    }
    if (g_mAlly) { N(N_REMOVE_PED_FROM_GROUP, g_mAlly); ForgetEntity(g_mAlly); }
    if (g_holding) N(N_CLEAR_PED_TASKS, Me());
    g_holding = 0;
    g_mActive = false;
}
// a reachable spot near p: walkable, flat, outside interiors and water (GET_SAFE_COORD_FOR_PED flags 4|8|16), and not on a
// roof far above the nearest road; otherwise the pavement by that road
static Vec3 ReachableSpot(Vec3 p) {
    Vec3 out{}, node{};
    bool haveNode = NB(N<int>(N_GET_CLOSEST_VEHICLE_NODE, p.x, p.y, p.z, &node, 1, 3.0f, 0.0f));
    float nodeD = haveNode ? std::hypot(node.x - p.x, node.y - p.y) : 1e9f;
    if (NB(N<int>(N_GET_SAFE_COORD_FOR_PED, p.x, p.y, p.z, 1, &out, 28)) && std::hypot(out.x - p.x, out.y - p.y) < 60.f &&
        (!haveNode || nodeD > 120.f || std::fabs(out.z - node.z) < 15.f)) return V3(out.x, out.y, out.z + 1.0f);
    if (haveNode && NB(N<int>(N_GET_SAFE_COORD_FOR_PED, node.x, node.y, node.z, 1, &out, 1 | 4 | 8))) return V3(out.x, out.y, out.z + 1.0f);
    if (haveNode) return V3(node.x, node.y, node.z + 1.0f);
    return p;
}
static void StartMission(const Mission &m) {
    if (g_mActive) { Notify("~r~Finish or quit your current job first."); return; }
    g_m = m; g_mActive = true; g_mStep = 0; g_stepInit = false; g_mVeh = 0; g_mAlly = 0; g_mKills = 0; g_mTake = 0;
    if (!m.freemode) JobEnter(); else OrgWorkStart(m.name);
    g_mEnds = m.timeLimitMs ? Now() + m.timeLimitMs : 0;
    Shard("~y~" + m.name, m.steps.empty() ? "" : m.steps[0].text);
    Log("mission start: %s (%d steps)", m.name.c_str(), (int)m.steps.size());
    if (!m.freemode) CoopOpen(m.name, m.steps.empty() ? Pos(Me()) : m.steps[0].pos, m.coopPay >= 0 ? m.coopPay : 4000 + 3000 * (int)m.steps.size());
}
static void FailMission(const std::string &why) {
    std::function<void()> cb = g_m.onFail;
    Mission done = g_m;
    Log("mission: failed at step %d: %s", (int)g_mStep + 1, why.c_str());
    if (done.freemode) OrgWorkEnd(false, done.name, 0); else CoopReport(COOP_FAILED, (int)g_mStep, Pos(Me()), why);
    CleanupMission();
    if (done.corona && g_missionEnd) g_missionEnd(false, why, done);
    else { Shard("~r~MISSION FAILED", why); Sound("ScreenFlash", "MissionFailedSounds"); }
    if (cb) cb();
}
static void PassMission() {
    std::function<void()> cb = g_m.onSuccess;
    Mission done = g_m;
    if (done.freemode) OrgWorkEnd(true, done.name, done.coopPay); else CoopReport(COOP_PASSED, (int)g_mStep, Pos(Me()), "");
    CleanupMission();
    if (!done.corona) Sound("Mission_Pass_Notify", "DLC_HEISTS_GENERAL_FRONTEND_SOUNDS");
    if (cb) cb();
    if (done.corona && g_missionEnd) g_missionEnd(true, "", done);
}
static bool g_mVehHeld = false;   // the vehicle to steal waits frozen until you're near: where the ground isn't loaded yet it would fall through it
static void VehRelease(Vec3 at) {
    if (!g_mVehHeld) return;
    g_mVehHeld = false;
    if (!g_mVeh || !Exists(g_mVeh)) return;
    N(N_SET_ENTITY_COORDS_NO_OFFSET, g_mVeh, at.x, at.y, at.z, 0, 0, 0);
    N(N_FREEZE_ENTITY_POSITION, g_mVeh, 0);
    N<int>(N_SET_VEHICLE_ON_GROUND_PROPERLY, g_mVeh, 5.0f);
}
static bool g_mAuto = false;   // mauto: a test plays the mission's steps by itself, and it ends unpaid
static void NextStep() {
    Step &s = g_m.steps[g_mStep];
    VehRelease(s.pos);
    if (s.onDone) s.onDone();
    if (!g_mActive) return;
    ClearStepThings();
    if (g_holding) { N(N_CLEAR_PED_TASKS, Me()); g_holding = 0; }
    g_mStep++;
    g_stepInit = false;
    if (g_mStep >= g_m.steps.size()) {
        if (g_mAuto) { Log("mauto: ALL STEPS DONE %s", g_m.name.c_str()); g_mStep = g_m.steps.size() - 1; FailMission("Test over."); }
        else PassMission();
    }
}
static void InitStep(Step &s) {
    g_stepInit = true; g_enemiesUp = false; g_snapped = false; g_holdMs = 0; g_collected = 0; g_holdLast = Now();
    if (s.onStart) s.onStart();
    if (s.wanted) { N(N_SET_PLAYER_WANTED_LEVEL, Player(), s.wanted, 0); N(N_SET_PLAYER_WANTED_LEVEL_NOW, Player(), 0); }
    if (s.chasers) SpawnChasers(s.chasers);
    if (!s.ally.empty() && !g_mAlly) {
        uint32_t am = Joaat(s.ally.c_str());
        if (LoadModel(am)) {
            Vec3 p = Pos(Me());
            g_mAlly = N<int>(N_CREATE_PED, 4, am, p.x + 1.5f, p.y + 1.0f, p.z, 0.f, 0, 0);
            N(N_SET_MODEL_AS_NO_LONGER_NEEDED, am);
            if (g_mAlly) {
                N(N_SET_ENTITY_AS_MISSION_ENTITY, g_mAlly, 1, 1);
                N(N_SET_PED_AS_GROUP_MEMBER, g_mAlly, N<int>(N_GET_PLAYER_GROUP, Player()));
                N(N_SET_ENTITY_MAX_HEALTH, g_mAlly, 500); N(N_SET_ENTITY_HEALTH, g_mAlly, 500, 0, 0);
                N(N_GIVE_WEAPON_TO_PED, g_mAlly, Joaat("weapon_pistol"), 500, 0, 1);
                int b = N<int>(N_ADD_BLIP_FOR_ENTITY, g_mAlly); N(N_SET_BLIP_COLOUR, b, 3); N(N_SET_BLIP_SCALE, b, 0.8f);
            }
        }
    }
    if (s.type == S_STEAL) {
        uint32_t vm = Joaat(s.vehicle.c_str());
        Vec3 p = s.pos; float h = s.heading;
        Vec3 out{}; float oh = h;
        if (!s.indoors && NB(N<int>(N_GET_CLOSEST_VEHICLE_NODE_WITH_HEADING, p.x, p.y, p.z, &out, &oh, 1, 3.0f, 0.0f)) && Dist(out, p) < 60.f) { p = out; h = oh; }
        if (LoadModel(vm)) {
            g_mVeh = N<int>(N_CREATE_VEHICLE, vm, p.x, p.y, p.z, h, 0, 0, 0);
            N(N_SET_MODEL_AS_NO_LONGER_NEEDED, vm);
            if (g_mVeh) {
                N(N_SET_ENTITY_AS_MISSION_ENTITY, g_mVeh, 1, 1);
                N<int>(N_SET_VEHICLE_ON_GROUND_PROPERLY, g_mVeh, 5.0f);
                g_mVehHeld = Dist(Pos(Me()), p) > 120.f;
                if (g_mVehHeld) N(N_FREEZE_ENTITY_POSITION, g_mVeh, 1);
                g_mVehBlip = AddBlip(g_mVeh, 225, 3, "Target vehicle");   // blue, like Online's vehicles to take
                s.pos = p;
            }
        }
    } else if (s.type == S_PICKUP) {
        // spawned when the player gets close (needs the ground to exist)
    } else {
        g_mBlip = CoordBlip(s.pos, 1, 5, "Objective", false);
        N(N_SET_BLIP_ROUTE, g_mBlip, 1);
        N(N_SET_BLIP_ROUTE_COLOUR, g_mBlip, 5);
    }
    if (s.type == S_ESCAPE) RemoveBlip(g_mBlip);
    if (s.type == S_DELIVER && g_mVeh && !g_mVehBlip) g_mVehBlip = AddBlip(g_mVeh, 225, 3, "Mission vehicle");
    if (s.type == S_PICKUP) { g_mBlip = CoordBlip(s.pos, 1, 5, "Objective", false); N(N_SET_BLIP_ROUTE, g_mBlip, 1); }
}
static void RaceBar(int row, const std::string &label, const std::string &value, bool big);
static void MeterBar(int row, const std::string &label, float frac, int r, int g, int b);
// the objective like Online's: the game's own subtitle at the bottom, kept up while the step lasts; a vehicle to take is
// blue (~b~) as in Online, green is for things to pick up; the time limit in Online's timer bar, red in the last minute
static void DrawObjective(std::string t, bool vehicle = false) {
    if (vehicle) for (size_t k; (k = t.find("~g~")) != std::string::npos;) t.replace(k, 3, "~b~");
    N(N_BEGIN_TEXT_COMMAND_PRINT, "STRING");
    N(N_ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME, t.c_str());
    N(N_END_TEXT_COMMAND_PRINT, 1, 1);
    if (g_mEnds) {
        int left = std::max(0, (g_mEnds - Now()) / 1000);
        char b[32]; std::snprintf(b, sizeof b, "%s%02d:%02d", left < 60 ? "~r~" : "", left / 60, left % 60);
        RaceBar(0, "TIME", b, false);
    }
    if (g_mTake) RaceBar(1, "TAKE", Money(g_mTake), false);
}
// mauto: every step done by moving the player onto it, as a check that each one starts, has what it needs and can end
static void MissionAuto(Step &s) {
    static int step = -1, at = 0, t0 = 0, lastPeds = -1;
    int now = Now(), me = Me();
    if (step != (int)g_mStep || now - t0 > 600000) {
        step = (int)g_mStep; t0 = now; at = now + 1500; lastPeds = -1;
        Log("mauto: step %d/%d type %d \"%s\" target %.0f %.0f %.0f", step + 1, (int)g_m.steps.size(), (int)s.type, s.text.c_str(), s.pos.x, s.pos.y, s.pos.z);
        return;
    }
    int alive = 0; float spread = 0.f;
    for (int p : g_mPeds) if (Exists(p) && !Dead(p)) { ++alive; spread = std::max(spread, Dist(Pos(p), s.pos)); }
    if (g_enemiesUp && alive != lastPeds && lastPeds < 0) Log("mauto:   %d enemies, furthest %.0f m from the target", alive, spread);
    if (g_enemiesUp) lastPeds = alive;
    if (now - t0 > 25000 + s.seconds * 1000) {
        Vec3 p = Pos(me);
        for (int p : g_mPeds) if (Exists(p) && !Dead(p)) Log("mauto:   ped %d health %d at %.0f m, invincible %d", p, N<int>(N_GET_ENTITY_HEALTH, p), Dist(Pos(p), s.pos), N<int>(N_GET_ENTITY_CAN_BE_DAMAGED, p) ? 0 : 1);
        Log("mauto: STUCK step %d: player %.0f %.0f %.0f, target %.0f %.0f %.0f, enemies %d, veh %d", step + 1, p.x, p.y, p.z, s.pos.x, s.pos.y, s.pos.z, alive, g_mVeh);
        NextStep();
        return;
    }
    if (now < at) return;
    at = now + 2000;
    auto go = [&](Vec3 v) { if (InAnyVehicle()) N(N_CLEAR_PED_TASKS_IMMEDIATELY, me); N(N_SET_ENTITY_COORDS_NO_OFFSET, me, v.x, v.y, v.z + 1.f, 0, 0, 0); };
    auto killAll = [&] { for (int p : g_mPeds) if (Exists(p) && !Dead(p)) N(N_SET_ENTITY_HEALTH, p, 0, 0, 0); };
    switch (s.type) {
    case S_GOTO: case S_HOLD: if (Dist(Pos(me), s.pos) > 1.f) go(s.pos); break;
    case S_KILL: if (g_enemiesUp || !s.enemies) killAll(); else go(s.pos); break;
    case S_PICKUP: {
        int o = 0;
        for (int e : g_mObjs) if (e) { o = e; break; }
        go(o ? Pos(o) : s.pos);
        break;
    }
    case S_STEAL:
        if (!g_mVeh) { Log("mauto: NO VEHICLE %s", s.vehicle.c_str()); NextStep(); return; }
        if (Dist(Pos(me), s.pos) > 40.f) { go(V3(s.pos.x + 8.f, s.pos.y, s.pos.z + 3.f)); break; }
        if (g_mVehHeld) break;
        {
            Vec3 v = Pos(g_mVeh);
            Log("mauto:   %s at %.1f %.1f %.1f, %.1f m above ground, %s", s.vehicle.c_str(), v.x, v.y, v.z, N<float>(N_GET_ENTITY_HEIGHT_ABOVE_GROUND, g_mVeh), NB(N<int>(N_IS_ENTITY_IN_WATER, g_mVeh)) ? "IN WATER" : "dry");
            N(N_SET_PED_INTO_VEHICLE, me, g_mVeh, -1);
        }
        break;
    case S_DELIVER:
        if (s.needMissionVehicle && g_mVeh) { N(N_SET_PED_INTO_VEHICLE, me, g_mVeh, -1); N(N_SET_ENTITY_COORDS_NO_OFFSET, g_mVeh, s.pos.x, s.pos.y, s.pos.z + 1.f, 0, 0, 0); }
        else go(s.pos);
        break;
    case S_ESCAPE: {
        killAll();
        N(N_CLEAR_PLAYER_WANTED_LEVEL, Player());
        Vec3 h = V3(713.3f, -1090.1f, 21.4f);
        if (s.escapeDist > 0.f) go(Dist2(h, s.pos) > s.escapeDist ? h : V3(-1200.f, -1400.f, 4.5f));
        break;
    }
    case S_CUSTOM: break;   // its own tick plays it (Org.inc)
    default: Log("mauto:   minigame step skipped"); NextStep(); break;
    }
}
static void EliteTick();
static void EliteDied();
static bool g_autoGod = false;
static void MissionTick() {
    if (g_autoGod && (!g_mActive || !g_mAuto)) { g_autoGod = false; N(N_SET_ENTITY_INVINCIBLE, Me(), 0); }
    if (!g_mActive || g_mStep >= g_m.steps.size()) return;
    int me = Me(); Vec3 mp = Pos(me);
    if (Dead(me)) { EliteDied(); FailMission("You died."); return; }
    EliteTick();
    if (g_mEnds && Now() > g_mEnds) { FailMission("You ran out of time."); return; }
    Step &s = g_m.steps[g_mStep];
    if (!g_stepInit) InitStep(s);
    if (!g_mActive) return;
    if (g_mAuto) { N(N_SET_ENTITY_INVINCIBLE, me, 1); g_autoGod = true; MissionAuto(s); if (!g_mActive || g_mStep >= g_m.steps.size()) return; }
    Step &cur = g_m.steps[g_mStep];
    if (&cur != &s) return;
    if (g_mAlly && (!Exists(g_mAlly) || Dead(g_mAlly))) { g_mAlly = 0; FailMission("Your crew member died."); return; }
    if (g_mVeh && (s.type == S_DELIVER || s.needMissionVehicle) && (!Exists(g_mVeh) || Dead(g_mVeh) || !NB(N<int>(N_IS_VEHICLE_DRIVEABLE, g_mVeh, 0)))) {
        g_mVeh = 0; FailMission("The vehicle was destroyed."); return;
    }
    // dead enemies leave the radar at once (their blips stayed and pointed at bodies)
    for (size_t i = 0; i < g_mPeds.size() && i < g_mPedBlips.size(); ++i)
        if (g_mPedBlips[i] && (!Exists(g_mPeds[i]) || Dead(g_mPeds[i]))) {
            RemoveBlip(g_mPedBlips[i]);
            if (Exists(g_mPeds[i]) && (N<int>(N_GET_PED_SOURCE_OF_DEATH, g_mPeds[i]) == me || NB(N<int>(N_HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY, g_mPeds[i], me, 1)))) ++g_mKills;
        }
    float d = Dist(mp, s.pos);
    // Every target onto a spot you can reach, once the area (collision, navmesh) is streamed in: roads for vehicles,
    // otherwise walkable ground outside closed interiors and water, never a rooftop high above the street
    bool snapAny = !s.indoors && (s.snapRoad || s.snapFoot || s.type == S_GOTO || s.type == S_PICKUP || s.type == S_HOLD || s.type == S_DELIVER);
    if (!g_snapped && d < 150.f && snapAny) {
        g_snapped = true;
        Vec3 out{}, before = s.pos;
        if (s.snapRoad && NB(N<int>(N_GET_CLOSEST_VEHICLE_NODE, s.pos.x, s.pos.y, s.pos.z, &out, 1, 3.0f, 0.0f)) && Dist(out, s.pos) < 80.f) s.pos = out;
        else if (s.type != S_DELIVER || s.snapFoot) s.pos = ReachableSpot(s.pos);
        if (Dist(before, s.pos) > 2.f) Log("mission: step %d target %.1f %.1f %.1f -> %.1f %.1f %.1f", (int)g_mStep, before.x, before.y, before.z, s.pos.x, s.pos.y, s.pos.z);
        if (g_mBlip) N(N_SET_BLIP_COORDS, g_mBlip, s.pos.x, s.pos.y, s.pos.z);
        d = Dist(mp, s.pos);
    }
    if (s.enemies && !g_enemiesUp && d < 230.f) { g_enemiesUp = true; SpawnEnemies(s); }
    // a minigame has the screen: no objective, no HUD
    if (g_hack.on || g_drill.on) {
        int won = g_hack.on ? HackTick() : DrillTick();
        if (won) {
            if (g_hack.on) HackEnd();
            if (g_drill.on) DrillEnd();
            HgCamOff();
            N(N_FREEZE_ENTITY_POSITION, me, 0);
            if (won > 0) NextStep();
        }
        return;
    }
    DrawObjective(s.text, s.type == S_STEAL || s.type == S_DELIVER);
    if (g_m.freemode) { if (s.type != S_CUSTOM) OrgWorkText(s.type == S_STEAL && g_mVeh && Exists(g_mVeh) ? Pos(g_mVeh) : s.pos, s.text); }
    else CoopTrack((int)g_mStep, s.type == S_STEAL && g_mVeh && Exists(g_mVeh) ? Pos(g_mVeh) : s.pos, s.text);
    bool inMissionVeh = g_mVeh && MyVehicle() == g_mVeh;
    switch (s.type) {
    case S_GOTO:
        if (d < 60.f) Marker(s.pos, 240, 200, 80);
        if (d < s.radius) NextStep();
        break;
    case S_CUSTOM: {
        int r = s.tick ? s.tick() : 1;
        if (r > 0) NextStep(); else if (r < 0) FailMission("You failed the work.");
        break;
    }
    case S_KILL: {   // all of them down, those left alive far behind on earlier steps aside
        bool any = false;
        for (int p : g_mPeds) if (Exists(p) && !Dead(p) && Dist(Pos(p), s.pos) < 150.f) any = true;
        if ((g_enemiesUp || !s.enemies) && !any) NextStep();   // no enemies of its own: the ones an earlier step brought
        break;
    }
    case S_STEAL:
        if (g_mVehHeld && d < 120.f) {
            N(N_REQUEST_COLLISION_AT_COORD, s.pos.x, s.pos.y, s.pos.z);
            if (d < 80.f) VehRelease(s.pos);
        }
        if (g_mVeh && inMissionVeh) { RemoveBlip(g_mVehBlip); NextStep(); }
        break;
    case S_DELIVER: {
        if (s.needMissionVehicle && g_mVeh && !inMissionVeh) {
            if (!g_mVehBlip) g_mVehBlip = AddBlip(g_mVeh, 225, 3, "Mission vehicle");
            DrawObjective("Get back in the ~b~vehicle~s~.");
            break;
        }
        RemoveBlip(g_mVehBlip);
        if (d < 80.f) Marker(s.pos, 240, 200, 80);
        Vec3 vp = s.needMissionVehicle && g_mVeh ? Pos(g_mVeh) : mp;
        if (Dist(vp, s.pos) < s.radius) NextStep();
        break;
    }
    case S_PICKUP:
        if (g_mObjs.empty() && g_collected == 0 && d < 120.f) {
            uint32_t om = Joaat(s.pickupModel);
            bool there = LoadModel(om);
            if (!there) { Log("mission: no model %s, a box instead", s.pickupModel); om = Joaat("prop_box_wood02a"); there = LoadModel(om); }
            if (!there) g_collected = s.pickups;   // don't block the job
            if (there) {
                for (int i = 0; i < s.pickups; ++i) {
                    float a = 6.283f * i / std::max(1, s.pickups), r = s.pickups > 1 ? 2.5f : 0.f;
                    float x = s.pos.x + std::cos(a) * r, y = s.pos.y + std::sin(a) * r;
                    float z = GroundAt(x, y, s.pos.z + 2.f, s.pos.z - 1.f);
                    int o = N<int>(N_CREATE_OBJECT, om, x, y, z, 0, 0, 0);
                    if (!o) continue;
                    N(N_PLACE_OBJECT_ON_GROUND_PROPERLY, o);
                    N(N_FREEZE_ENTITY_POSITION, o, 1);
                    g_mObjs.push_back(o);
                    int b = N<int>(N_ADD_BLIP_FOR_ENTITY, o); N(N_SET_BLIP_COLOUR, b, 2); N(N_SET_BLIP_SCALE, b, 0.8f);
                    g_mObjBlips.push_back(b);
                }
                N(N_SET_MODEL_AS_NO_LONGER_NEEDED, om);
                RemoveBlip(g_mBlip);
                if (g_mObjs.empty()) g_collected = s.pickups;   // could not spawn: don't block the job
            }
        }
        for (size_t i = 0; i < g_mObjs.size(); ++i) {
            if (!g_mObjs[i]) continue;
            Vec3 op = Pos(g_mObjs[i]);
            if (Dist(mp, op) < 2.0f && !InAnyVehicle()) {
                DeleteEntity(g_mObjs[i]);
                RemoveBlip(g_mObjBlips[i]);
                g_collected++;
                Sound("PICK_UP", "HUD_FRONTEND_DEFAULT_SOUNDSET");
            }
        }
        if (g_collected >= s.pickups) NextStep();
        break;
    case S_HOLD: {
        if (d < 50.f) Marker(s.pos, 240, 200, 80);
        int now = Now();
        bool inside = d < s.radius && !InAnyVehicle();
        if (inside) {
            if (!g_holding) { if (!s.holdStill) N(N_TASK_START_SCENARIO_IN_PLACE, me, "WORLD_HUMAN_WELDING", 0, 1); g_holding = 1; }
            g_holdMs += now - g_holdLast;
        } else if (g_holding) { N(N_CLEAR_PED_TASKS, me); g_holding = 0; }
        g_holdLast = now;
        float frac = std::min(1.f, g_holdMs / (s.seconds * 1000.f));
        MeterBar(1, "PROGRESS", frac, 240, 200, 80);
        if (frac >= 1.f) NextStep();
        break;
    }
    case S_HACK:
    case S_DRILL:
        if (d < 30.f) Marker(s.pos, 240, 200, 80);
        if (d < s.radius && !InAnyVehicle() && GuardsNear(mp)) Help("Deal with the guards first.");
        else if (d < s.radius && !InAnyVehicle()) {
            Help(s.type == S_HACK ? "Press ~INPUT_CONTEXT~ to start hacking." : "Press ~INPUT_CONTEXT~ to start drilling.");
            if (JustPressed(51)) {
                N(N_SET_ENTITY_COORDS_NO_OFFSET, me, s.pos.x, s.pos.y, s.pos.z, 0, 0, 0);
                N(N_SET_ENTITY_HEADING, me, s.heading);
                N(N_FREEZE_ENTITY_POSITION, me, 1);
                if (s.type == S_HACK) HackStart();
                else {
                    DrillStart();
                    float r = s.heading * 0.0174533f;   // over the shoulder, onto the lockers
                    HgCamOn(V3(s.pos.x + std::sin(r) * 0.9f + std::cos(r) * 0.5f, s.pos.y - std::cos(r) * 0.9f + std::sin(r) * 0.5f, s.pos.z + 0.75f),
                            V3(s.pos.x - std::sin(r) * 0.9f, s.pos.y + std::cos(r) * 0.9f, s.pos.z + 0.45f), 50.f);
                }
            }
        }
        break;
    case S_PLANT: {   // a thermal charge on a gate: the animation, the charge burns on it, the gate opens
        const char *dict = "anim@heists@ornate_bank@thermal_charge";
        if (!g_plant.phase) {
            if (d < 30.f) Marker(s.pos, 240, 200, 80);
            N(N_REQUEST_ANIM_DICT, dict);
            N(N_REQUEST_NAMED_PTFX_ASSET, "scr_ornate_heist");
            if (d < s.radius && !InAnyVehicle() && GuardsNear(mp)) Help("Deal with the guards first.");
            else if (d < s.radius && !InAnyVehicle()) {
                Help("Press ~INPUT_CONTEXT~ to plant the thermal charge.");
                uint32_t pm = Joaat("hei_prop_heist_thermite");
                if (JustPressed(51) && LoadModel(pm)) {
                    N(N_SET_ENTITY_COORDS_NO_OFFSET, me, s.pos.x, s.pos.y, s.pos.z, 0, 0, 0);
                    N(N_SET_ENTITY_HEADING, me, s.heading);
                    N(N_FREEZE_ENTITY_POSITION, me, 1);
                    N(N_TASK_PLAY_ANIM, me, dict, "thermal_charge", 8.f, -8.f, -1, 0, 0.f, 0, 0, 0);
                    g_plant.prop = N<int>(N_CREATE_OBJECT, pm, mp.x, mp.y, mp.z, 0, 0, 0);
                    if (g_plant.prop) N(N_ATTACH_ENTITY_TO_ENTITY, g_plant.prop, me, N<int>(N_GET_PED_BONE_INDEX, me, 28422), 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0, 0, 0, 0, 2, 1);
                    N(N_SET_MODEL_AS_NO_LONGER_NEEDED, pm);
                    g_plant.phase = 1; g_plant.at = Now();
                }
            }
        } else if (g_plant.phase == 1 && Now() - g_plant.at > 3200) {   // on the gate now, burning
            N(N_FREEZE_ENTITY_POSITION, me, 0);
            N(N_CLEAR_PED_TASKS, me);
            float r = s.heading * 0.0174533f;
            Vec3 at = V3(s.pos.x - std::sin(r) * 0.65f, s.pos.y + std::cos(r) * 0.65f, s.pos.z + 0.2f);
            if (g_plant.prop) {
                N(N_DETACH_ENTITY, g_plant.prop, 1, 1);
                N(N_SET_ENTITY_COORDS_NO_OFFSET, g_plant.prop, at.x, at.y, at.z, 0, 0, 0);
                N(N_SET_ENTITY_HEADING, g_plant.prop, s.heading);
                N(N_FREEZE_ENTITY_POSITION, g_plant.prop, 1);
            }
            uint32_t fm = Joaat("hei_prop_heist_thermite_flash");
            if (LoadModel(fm)) {
                if (g_plant.prop) DeleteEntity(g_plant.prop);
                g_plant.prop = N<int>(N_CREATE_OBJECT_NO_OFFSET, fm, at.x, at.y, at.z, 0, 0, 0);
                if (g_plant.prop) { N(N_SET_ENTITY_HEADING, g_plant.prop, s.heading); N(N_FREEZE_ENTITY_POSITION, g_plant.prop, 1); }
                N(N_SET_MODEL_AS_NO_LONGER_NEEDED, fm);
            }
            N(N_USE_PARTICLE_FX_ASSET, "scr_ornate_heist");
            g_plant.fx = N<int>(N_START_PARTICLE_FX_LOOPED_AT_COORD, "scr_heist_ornate_thermal_burn_patch", at.x, at.y, at.z, 0.f, 0.f, s.heading, 1.f, 0, 0, 0, 0);
            N(N_USE_PARTICLE_FX_ASSET, "scr_ornate_heist");
            g_plant.drip = N<int>(N_START_PARTICLE_FX_LOOPED_AT_COORD, "scr_heist_ornate_metal_drip", at.x, at.y, at.z, 0.f, 0.f, s.heading, 1.f, 0, 0, 0, 0);
            N(N_TASK_PLAY_ANIM, me, dict, "cover_eyes_loop", 4.f, -4.f, -1, 49, 0.f, 0, 0, 0);
            Sound("Thermal_Burn", "DLC_HEISTS_GENERAL_FRONTEND_SOUNDS");
            g_plant.phase = 2; g_plant.at = Now();
        } else if (g_plant.phase == 2) {
            Help("The charge is burning: stand back.");
            if (Now() - g_plant.at > 7000) {
                PlantClear();
                N(N_STOP_ANIM_TASK, me, dict, "cover_eyes_loop", -4.f);
                HgDoorLock(s.door.c_str(), s.doorAt.x, s.doorAt.y, s.doorAt.z, false);
                HgDoorTurn(s.door.c_str(), s.doorAt.x, s.doorAt.y, s.doorAt.z, s.doorOpen);
                Sound("PICK_UP", "HUD_FRONTEND_DEFAULT_SOUNDSET");
                NextStep();
            }
        }
        break;
    }
    case S_LOOT: {   // a cash trolley: the grab with its intro and exit, the take going up, the empty trolley left behind
        const char *dict = "anim@heists@ornate_bank@grab_cash";
        int t = 0;
        for (auto &e : g_trolleys) if (e.first == (int)g_mStep) t = e.second;
        if (g_trolleys.empty() && d < 60.f) {   // all of the mission's at once: the next ones are in sight behind their gates
            uint32_t tm = Joaat("hei_prop_hei_cash_trolly_01");
            if (LoadModel(tm)) {
                for (size_t i = g_mStep; i < g_m.steps.size(); ++i) {
                    const Step &o = g_m.steps[i];
                    if (o.type != S_LOOT) continue;
                    int e = N<int>(N_CREATE_OBJECT_NO_OFFSET, tm, o.pos.x, o.pos.y, o.pos.z - 1.f, 0, 0, 0);
                    if (e) { N(N_SET_ENTITY_HEADING, e, o.heading + 180.f); N(N_PLACE_OBJECT_ON_GROUND_PROPERLY, e); N(N_FREEZE_ENTITY_POSITION, e, 1); }
                    g_trolleys.push_back({(int)i, e});
                }
                N(N_SET_MODEL_AS_NO_LONGER_NEEDED, tm);
            }
        }
        if (!g_loot.phase) {
            if (d < 30.f) Marker(s.pos, 114, 204, 114);
            N(N_REQUEST_ANIM_DICT, dict);
            if (d < s.radius && !InAnyVehicle() && GuardsNear(mp)) Help("Deal with the guards first.");
            else if (d < s.radius && !InAnyVehicle() && NB(N<int>(N_HAS_ANIM_DICT_LOADED, dict))) {
                Help("Press ~INPUT_CONTEXT~ to grab the cash.");
                if (JustPressed(51)) {
                    float r = s.heading * 0.0174533f;
                    N(N_SET_ENTITY_COORDS_NO_OFFSET, me, s.pos.x + std::sin(r) * 0.85f, s.pos.y - std::cos(r) * 0.85f, s.pos.z, 0, 0, 0);
                    N(N_SET_ENTITY_HEADING, me, s.heading);
                    N(N_FREEZE_ENTITY_POSITION, me, 1);
                    N(N_TASK_PLAY_ANIM, me, dict, "intro", 8.f, -8.f, -1, 2, 0.f, 0, 0, 0);
                    g_loot.phase = 1; g_loot.at = Now(); g_loot.from = g_mTake;
                }
            }
        } else if (g_loot.phase == 1) {
            if (Now() - g_loot.at > 1400) {
                N(N_TASK_PLAY_ANIM, me, dict, "grab", 4.f, -4.f, -1, 1, 0.f, 0, 0, 0);
                uint32_t pm = Joaat("hei_prop_heist_cash_pile");
                if (LoadModel(pm)) {   // the stack in the hand, as the original's
                    g_loot.pile = N<int>(N_CREATE_OBJECT, pm, mp.x, mp.y, mp.z, 0, 0, 0);
                    if (g_loot.pile) N(N_ATTACH_ENTITY_TO_ENTITY, g_loot.pile, me, N<int>(N_GET_PED_BONE_INDEX, me, 60309), 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0, 0, 0, 0, 2, 1);
                    N(N_SET_MODEL_AS_NO_LONGER_NEEDED, pm);
                }
                g_loot.phase = 2; g_loot.at = Now();
            }
        } else if (g_loot.phase == 2) {
            const int ms = std::max(1, s.seconds) * 1000;
            float f = std::min(1.f, (Now() - g_loot.at) / (float)ms);
            int tk = g_loot.from + (int)(s.take * f);
            if (tk / 2500 != g_mTake / 2500) Sound("LOCAL_PLYR_CASH_COUNTER_INCREASE", "DLC_HEISTS_GENERAL_FRONTEND_SOUNDS");
            g_mTake = tk;
            if (f >= 1.f) {
                Sound("LOCAL_PLYR_CASH_COUNTER_COMPLETE", "DLC_HEISTS_GENERAL_FRONTEND_SOUNDS");
                if (g_loot.pile) DeleteEntity(g_loot.pile);
                N(N_TASK_PLAY_ANIM, me, dict, "exit", 4.f, -4.f, -1, 2, 0.f, 0, 0, 0);
                uint32_t em = Joaat("hei_prop_hei_cash_trolly_03");   // the empty one stays
                if (t && LoadModel(em)) {
                    Vec3 tp = Pos(t); float th = N<float>(N_GET_ENTITY_HEADING, t);
                    int e = N<int>(N_CREATE_OBJECT_NO_OFFSET, em, tp.x, tp.y, tp.z, 0, 0, 0);
                    if (e) {
                        N(N_SET_ENTITY_HEADING, e, th); N(N_FREEZE_ENTITY_POSITION, e, 1);
                        for (auto &o : g_trolleys) if (o.first == (int)g_mStep) { DeleteEntity(o.second); o.second = e; }
                    }
                    N(N_SET_MODEL_AS_NO_LONGER_NEEDED, em);
                }
                g_loot.phase = 3; g_loot.at = Now();
            }
        } else if (g_loot.phase == 3 && Now() - g_loot.at > 1300) {
            N(N_CLEAR_PED_TASKS, me);
            N(N_FREEZE_ENTITY_POSITION, me, 0);
            g_loot.phase = 0;
            NextStep();
        }
        break;
    }
    case S_ESCAPE: {
        int wanted = N<int>(N_GET_PLAYER_WANTED_LEVEL, Player());
        bool farEnough = s.escapeDist <= 0.f || Dist2(mp, s.pos) > s.escapeDist;
        bool enemiesNear = false;
        for (int p : g_mPeds) if (Exists(p) && !Dead(p) && Dist(Pos(p), mp) < 120.f) enemiesNear = true;
        if (wanted == 0 && farEnough && !enemiesNear) NextStep();
        break;
    }
    }
}

// Mission building blocks
static Step Goto(const std::string &t, Vec3 p, float r = 6.f) { Step s; s.type = S_GOTO; s.text = t; s.pos = p; s.radius = r; return s; }
static Step Pickup(const std::string &t, Vec3 p, int n = 1, const char *model = "prop_box_wood02a") { Step s; s.type = S_PICKUP; s.text = t; s.pos = p; s.pickups = n; s.pickupModel = model; return s; }
static Step Steal(const std::string &t, Vec3 p, float h, const char *vehicle) { Step s; s.type = S_STEAL; s.text = t; s.pos = p; s.heading = h; s.vehicle = vehicle; return s; }
static Step Deliver(const std::string &t, Vec3 p, bool inVehicle = true) { Step s; s.type = S_DELIVER; s.text = t; s.pos = p; s.radius = 8.f; s.needMissionVehicle = inVehicle; s.snapRoad = inVehicle; return s; }
static Step Hold(const std::string &t, Vec3 p, int seconds) { Step s; s.type = S_HOLD; s.text = t; s.pos = p; s.radius = 2.5f; s.seconds = seconds; return s; }
// the heists' minigames: at this spot, facing this way, on E
static Step HackAt(const std::string &t, Vec3 p, float h) { Step s; s.type = S_HACK; s.text = t; s.pos = p; s.heading = h; s.radius = 1.5f; s.indoors = true; return s; }
static Step PlantAt(const std::string &t, Vec3 p, float h, const char *door, Vec3 doorAt, float doorOpen) { Step s; s.type = S_PLANT; s.text = t; s.pos = p; s.heading = h; s.radius = 1.5f; s.indoors = true; s.door = door; s.doorAt = doorAt; s.doorOpen = doorOpen; return s; }
static Step LootAt(const std::string &t, Vec3 p, float h, int take, int seconds) { Step s; s.type = S_LOOT; s.text = t; s.pos = p; s.heading = h; s.radius = 1.8f; s.indoors = true; s.take = take; s.seconds = seconds; return s; }
static Step DrillAt(const std::string &t, Vec3 p, float h) { Step s; s.type = S_DRILL; s.text = t; s.pos = p; s.heading = h; s.radius = 1.5f; s.indoors = true; return s; }
static Step KillAll(const std::string &t, Vec3 p, int n, const char *model, const char *weapon) { Step s; s.type = S_KILL; s.text = t; s.pos = p; s.indoors = true; s.enemies = n; s.enemyModel = model; s.enemyWeapon = weapon; return s; }
static Step Escape(const std::string &t, Vec3 p = V3(0, 0, 0), float dist = 0.f) { Step s; s.type = S_ESCAPE; s.text = t; s.pos = p; s.escapeDist = dist; return s; }
static Step Enemies(Step s, int n, const char *model, const char *weapon) { s.enemies = n; s.enemyModel = model; s.enemyWeapon = weapon; return s; }

static const float DROPS[][3] = {
    {-147.0f, 6304.0f, 31.5f}, {1961.0f, 3740.0f, 32.3f}, {1705.0f, 4720.0f, 42.1f}, {568.0f, 2735.0f, 42.0f}, {-3170.0f, 1100.0f, 20.8f},
    {-1450.0f, -380.0f, 38.0f}, {-1200.0f, -1400.0f, 4.4f}, {850.0f, -2350.0f, 30.0f}, {870.0f, -1000.0f, 30.0f}, {1150.0f, -650.0f, 57.0f},
    {300.0f, 200.0f, 104.3f}, {-700.0f, -200.0f, 37.0f}, {200.0f, -3000.0f, 6.0f}, {-200.0f, -2500.0f, 6.0f}, {2580.0f, 360.0f, 108.5f}, {-2200.0f, 4250.0f, 47.0f},
};
static const float HOSTILE_SPOTS[][3] = {
    {480.0f, -3060.0f, 6.1f}, {1180.0f, -3110.0f, 5.9f}, {-600.0f, 5300.0f, 70.2f}, {1400.0f, 3600.0f, 34.9f}, {2700.0f, 1550.0f, 24.5f},
    {-1100.0f, 4930.0f, 218.0f}, {2430.0f, 4970.0f, 46.0f}, {-60.0f, -2500.0f, 6.0f}, {870.0f, -2350.0f, 30.0f}, {-480.0f, 6270.0f, 13.0f},
};
static const float PARKING[][4] = {
    {-1149.2f, -1993.5f, 13.2f, 316.f}, {-340.6f, -876.5f, 31.1f, 167.f}, {215.1f, -806.8f, 30.7f, 250.f}, {-1607.9f, -830.2f, 10.0f, 140.f},
    {1128.8f, -779.1f, 57.6f, 0.f}, {-2033.0f, -462.0f, 11.4f, 140.f}, {109.8f, 6608.9f, 31.8f, 315.f}, {1692.0f, 3592.0f, 35.6f, 210.f},
};
static const char *GANGS[][2] = {{"g_m_y_mexgoon_01", "weapon_microsmg"}, {"g_m_y_lost_01", "weapon_sawnoffshotgun"}, {"g_m_y_ballaorig_01", "weapon_pistol"},
                                  {"g_m_y_korean_01", "weapon_smg"}, {"g_m_m_armgoon_01", "weapon_carbinerifle"}, {"g_m_y_salvagoon_01", "weapon_assaultrifle"}};
static const char *STEAL_CARS[] = {"zentorno", "t20", "osiris", "entityxf", "reaper", "fmj", "pfister811", "tempesta", "italigtb", "nero", "seven70", "xa21", "turismor", "cheetah"};
template <size_t K, size_t M> static Vec3 PickSpot(const float (&a)[K][M]) { int i = Rand((int)K); return V3(a[i][0], a[i][1], a[i][2]); }
static Vec3 Safehouse() {
    int i = FindProp(g_spawnProp);
    if (i >= 0 && PROPS[i].type != T_VILLA) return PropExt(i);
    for (auto &o : g_props) { int k = FindProp(o); if (k >= 0 && TYPES[PROPS[k].type].residence && PROPS[k].type != T_VILLA) return PropExt(k); }
    return V3(716.8f, -962.0f, 30.4f);   // Lester's garment factory
}

// ---------------------------------------------------------------- Business missions
static void StealSupplies(int pi) {
    const char *(&gang)[2] = GANGS[Rand(6)];
    Mission m; m.name = "STEAL SUPPLIES";
    Step a = Pickup("Steal the ~g~supplies~s~ from the rival gang.", PickSpot(HOSTILE_SPOTS), 1, "prop_box_wood02a");
    a.snapFoot = true;
    m.steps.push_back(Enemies(a, 4 + Rand(3), gang[0], gang[1]));
    m.steps.push_back(Goto(std::string("Take the supplies to ~y~") + PROPS[pi].name + "~s~.", PropExt(pi), 5.f));
    std::string prop = PROPS[pi].name;
    m.timeLimitMs = 20 * 60000;
    m.onSuccess = [prop] {
        if (BizState *b = BizOf(prop)) b->supplies = std::min(100.f, b->supplies + 40.f);
        AddCash(0); Save(); GiveRP(500, "supplies stolen");
        Shard("~g~SUPPLIES DELIVERED", "Supplies +40%");
    };
    StartMission(m);
}
static void SellProduct(int pi) {
    BizState *b = BizOf(PROPS[pi].name);
    const BizInfo *info = ProductionOf(PROPS[pi].type);
    if (!b || !info) return;
    if (b->stock < 5.f) { Notify("~r~There is no product to sell."); return; }
    int value = (int)(info->fullValue * b->stock / 100.f);
    int drops = b->stock > 50.f ? 2 : 1;
    if (PROPS[pi].type == T_DATACENTER) {   // DataNet: local buyers, or buyers across Los Santos for more (like the Bunker's sale)
        value = (int)(value * DcSellBonus(pi) * (g_dcSellFar ? 1.5f : 1.f));
        if (g_dcSellFar) drops++;
        g_dcSellFar = false;
    }
    Mission m; m.name = std::string("SELL ") + info->product;
    for (auto &c : m.name) c = (char)toupper((unsigned char)c);
    std::string prop = PROPS[pi].name;
    Vec3 ext = PropExt(pi);
    Step get = Goto("Get in the ~b~delivery vehicle~s~.", ext, 3.f);
    std::string veh = info->vehicle;
    get.type = S_STEAL; get.vehicle = veh; get.heading = PROPS[pi].h;
    m.steps.push_back(get);
    for (int i = 0; i < drops; ++i) {
        Step d = Deliver(std::string("Deliver the ") + info->product + " to the ~y~buyer~s~ (" + std::to_string(i + 1) + "/" + std::to_string(drops) + ").", PickSpot(DROPS));
        if (i == 0 && Rand(2)) d.chasers = 1 + Rand(2);
        if (Rand(3) == 0) d.wanted = 2;
        m.steps.push_back(d);
    }
    m.timeLimitMs = 25 * 60000;
    float stock = b->stock;
    m.onSuccess = [prop, value, stock] {
        if (BizState *s = BizOf(prop)) s->stock = std::max(0.f, s->stock - stock);
        AddCash(value); Save(); GiveRP(1500, "product sold");
        Shard("~g~SALE COMPLETE", "You earned " + Money(value));
    };
    m.onFail = [prop] { if (BizState *s = BizOf(prop)) { s->stock = std::max(0.f, s->stock * 0.5f); Save(); } };
    StartMission(m);
}
static void SourceCargo(int pi, int shipment = 0) {   // shipment: crates bought on SecuroServ (warehouses)
    int type = PROPS[pi].type;
    std::string prop = PROPS[pi].name;
    Mission m;
    if (type == T_VEHWARE) {
        m.name = "SOURCE VEHICLE";
        int k = Rand((int)(sizeof PARKING / sizeof *PARKING));
        const char *car = STEAL_CARS[Rand((int)(sizeof STEAL_CARS / sizeof *STEAL_CARS))];
        Step s = Steal("Steal the ~g~high-end vehicle~s~.", V3(PARKING[k][0], PARKING[k][1], PARKING[k][2]), PARKING[k][3], car);
        if (Rand(2)) s = Enemies(s, 3, "g_m_y_korean_01", "weapon_pistol");
        m.steps.push_back(s);
        m.steps.push_back(Deliver(std::string("Take it to your ~y~warehouse~s~."), PropExt(pi)));
        m.onSuccess = [prop] { if (BizState *b = BizOf(prop)) b->stock = std::min(10.f, b->stock + 1.f); Save(); GiveRP(800, "vehicle sourced"); Shard("~g~VEHICLE SOURCED", "Stored in your warehouse"); };
    } else {
        m.name = type == T_OFFICE || type == T_WAREHOUSE ? "SOURCE SPECIAL CARGO" : "SOURCE AIR FREIGHT";
        const char *(&gang)[2] = GANGS[Rand(6)];
        int crates = shipment > 0 ? shipment : type == T_OFFICE ? 1 + Rand(3) : 2 + Rand(3);
        int cap = CargoMaxP(pi);
        Step a = Pickup("Collect the ~g~crates~s~.", PickSpot(HOSTILE_SPOTS), crates, "prop_box_wood02a");
        a.snapFoot = true;
        m.steps.push_back(Enemies(a, 5, gang[0], gang[1]));
        m.steps.push_back(Goto(std::string("Take the cargo to ~y~") + prop + "~s~.", PropExt(pi), 5.f));
        m.onSuccess = [prop, crates, cap] { if (BizState *b = BizOf(prop)) b->stock = std::min((float)cap, b->stock + crates); Save(); GiveRP(700, "cargo sourced"); Shard("~g~CARGO SOURCED", std::to_string(crates) + " crate(s) stored"); };
    }
    m.timeLimitMs = 20 * 60000;
    StartMission(m);
}
static void SellCargo(int pi) {
    int type = PROPS[pi].type;
    BizState *b = BizOf(PROPS[pi].name);
    if (!b || b->stock < 1.f) { Notify("~r~You have nothing to sell yet."); return; }
    std::string prop = PROPS[pi].name;
    Mission m;
    int count = type == T_VEHWARE ? 1 : (int)b->stock;
    int value = CargoTotal(pi, count);
    m.name = type == T_VEHWARE ? "EXPORT VEHICLE" : "SELL CARGO";
    Step get; get.type = S_STEAL; get.text = "Get in the ~b~vehicle~s~."; get.pos = PropExt(pi); get.heading = PROPS[pi].h;
    get.vehicle = type == T_VEHWARE ? STEAL_CARS[Rand((int)(sizeof STEAL_CARS / sizeof *STEAL_CARS))] : type == T_OFFICE || type == T_WAREHOUSE ? "brickade" : "mule";
    m.steps.push_back(get);
    Step d = Deliver("Deliver it to the ~y~buyer~s~.", type == T_VEHWARE ? V3(1200.f, -3000.f, 5.9f) : PickSpot(DROPS));
    if (Rand(2)) d.chasers = 1;
    m.steps.push_back(d);
    m.timeLimitMs = 25 * 60000;
    m.onSuccess = [prop, count, value, type] {
        int pay = value;
        if (BizState *s = BizOf(prop)) s->stock = std::max(0.f, s->stock - count);
        AddCash(pay); Save(); GiveRP(type == T_VEHWARE ? 1000 : 1500, "cargo sold");
        Shard("~g~SALE COMPLETE", "You earned " + Money(pay));
    };
    StartMission(m);
}
// Data center: a client pays to break into a corporate server. Get there, hack it on site while security tries to stop you,
// lose the police. Pays more with better equipment; the stolen data also adds to the stock.
static const float HACK_TARGETS[][3] = {
    {-1047.3f, -233.6f, 39.0f}, {105.1f, -744.6f, 45.8f}, {-68.5f, -800.4f, 44.2f}, {7.1f, -706.6f, 46.0f}, {-1582.0f, -558.0f, 34.9f},
    {253.1f, -366.8f, 44.6f}, {-1379.3f, -503.0f, 33.2f}, {150.6f, -1040.5f, 29.4f}, {-603.6f, -1123.0f, 22.3f}, {1210.5f, -3001.0f, 5.9f},
};
static float DcSpeed(int pi);
static void HackContract(int pi) {
    std::string prop = PROPS[pi].name;
    Mission m; m.name = "HACKING CONTRACT";
    Vec3 t = PickSpot(HACK_TARGETS);
    m.steps.push_back(Goto("Go to the ~y~client's target~s~.", t, 25.f));
    Step h = Hold("Stay by the ~g~server terminal~s~ while the hack runs.", t, DcHackSeconds(pi));
    h.snapFoot = true;
    m.steps.push_back(Enemies(h, 4 + Rand(3), "s_m_m_security_01", "weapon_pistol"));
    Step e = Escape("Lose the ~r~police~s~.");
    e.wanted = DcHackWanted(pi);
    m.steps.push_back(e);
    m.timeLimitMs = 20 * 60000;
    int pay = (int)((55000 + Rand(40000) + (int)((DcSpeed(pi) - 1.f) * 50000)) * DcHackBonus(pi));
    m.onSuccess = [prop, pay] {
        if (BizState *b = BizOf(prop)) b->stock = std::min(100.f, b->stock + 15.f);
        AddCash(pay); Save(); GiveRP(1200, "hacking contract");
        Shard("~g~CONTRACT COMPLETE", "You earned " + Money(pay) + " - data stock +15%");
    };
    StartMission(m);
}
static void ClientJob(int pi) {      // auto shop / agency contracts
    int type = PROPS[pi].type;
    Mission m;
    if (type == T_AUTOSHOP) {
        m.name = "CLIENT JOB";
        Step get; get.type = S_STEAL; get.text = "Get in the ~b~customer's car~s~."; get.pos = PropExt(pi); get.heading = PROPS[pi].h;
        static const char *cars[] = {"sultan2", "jester4", "zr350", "euros", "futo2", "calico", "remus", "rt3000", "comet6", "vectre"};
        get.vehicle = cars[Rand(10)];
        m.steps.push_back(get);
        m.steps.push_back(Deliver("Deliver the car to its ~y~owner~s~ without damage.", PickSpot(DROPS)));
        int pay = 25000 + Rand(20000);
        m.coopPay = pay / 2;
        m.onSuccess = [pay] { AddCash(pay); GiveRP(800, "client job"); Shard("~g~CLIENT JOB COMPLETE", "You earned " + Money(pay)); };
    } else {
        m.name = "SECURITY CONTRACT";
        const char *(&gang)[2] = GANGS[Rand(6)];
        Step a = Goto("Rescue the ~b~client~s~ held by the gang.", PickSpot(HOSTILE_SPOTS), 6.f);
        a.snapFoot = true;
        m.steps.push_back(Enemies(a, 6, gang[0], gang[1]));
        Step e = Escape("Lose the ~r~cops~s~ and take the client to safety.");
        e.ally = "a_m_y_business_02"; e.wanted = 2;
        m.steps.push_back(e);
        m.steps.push_back(Goto("Drop the client at the ~y~Agency~s~.", PropExt(pi), 6.f));
        int pay = 40000 + Rand(30000);
        m.coopPay = pay / 2;
        m.onSuccess = [pay] { AddCash(pay); GiveRP(1000, "security contract"); Shard("~g~CONTRACT COMPLETE", "You earned " + Money(pay)); };
    }
    m.timeLimitMs = 25 * 60000;
    StartMission(m);
}

#include "Ventures.inc"

// ---------------------------------------------------------------- Cayo Perico
static bool g_cayo = false, g_cayoMap = false;
static const Vec3 CAYO = V3(4840.f, -5170.f, 0.f);
static void EnableCayo(bool on) {
    if (on == g_cayo) return;
    g_cayo = on;
    N(N_SET_ISLAND_ENABLED, "HeistIsland", on ? 1 : 0);
    N(N_LOAD_GLOBAL_WATER_FILE, on ? 1 : 0);
    N(N_SET_ALLOW_STREAM_HEIST_ISLAND_NODES, on ? 1 : 0);
    N(N_SET_SCENARIO_GROUP_ENABLED, "Heist_Island_Peds", on ? 1 : 0);
    Log("cayo perico: %s", on ? "on" : "off");
}
static void CayoTick() {
    if (!g_cayo) return;
    Vec3 mp = Pos(Me());
    float d = Dist2(mp, CAYO);
    bool onIsland = d < 2600.f;
    if (onIsland != g_cayoMap) { g_cayoMap = onIsland; N(N_SET_USE_ISLAND_MAP, onIsland ? 1 : 0); }
    if (d > 5000.f && !g_mActive) EnableCayo(false);
}
static void TravelCayo(float x, float y, float z, float h, const char *boat) {
    EnableCayo(true);
    int me = Me();
    N(N_DO_SCREEN_FADE_OUT, 500);
    Wait(600);
    if (boat) {
        uint32_t m = Joaat(boat);
        if (LoadModel(m)) {
            int v = N<int>(N_CREATE_VEHICLE, m, x, y, 0.5f, h, 0, 0, 0);
            N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m);
            if (v) { N(N_SET_ENTITY_AS_MISSION_ENTITY, v, 1, 1); N(N_SET_PED_INTO_VEHICLE, me, v, -1); ForgetEntity(v); }
        }
        Wait(800);
        N(N_DO_SCREEN_FADE_IN, 500);
    } else {
        N(N_DO_SCREEN_FADE_IN, 0);
        Teleport(x, y, z, h);
    }
}

// ---------------------------------------------------------------- Heists
struct HeistDef { const char *name, *desc; int needType, fee, payout, rp; int stages; const char *stageNames[6]; };
static const HeistDef HEISTS[NHEISTS] = {
    {"The Fleeca Job", "Lester's warm-up: drill a Fleeca vault on the Great Ocean Highway.", -2, 25000, 230000, 3000, 3, {"Scope Out", "Kuruma", "Finale"}},
    {"The Prison Break", "Break Rashkovsky out of Bolingbroke Penitentiary.", -2, 40000, 1000000, 6000, 5, {"Plane", "Bus", "Station", "Wet Work", "Finale"}},
    {"The Humane Labs Raid", "Steal the experimental compound from Humane Labs.", -2, 50000, 1350000, 7000, 6, {"Key Codes", "Insurgents", "EMP", "Valkyrie", "Deliver EMP", "Finale"}},
    {"Series A Funding", "Fund Trevor's business with the product of four crews.", -2, 50000, 800000, 6000, 6, {"Coke", "Trash Truck", "Bikers", "Weed", "Steal Meth", "Finale"}},
    {"The Pacific Standard Job", "Rob the vault of the Pacific Standard bank.", -2, 75000, 1250000, 8000, 6, {"Vans", "Signal", "Hack", "Convoy", "Bikes", "Finale"}},
    {"The Diamond Casino Heist", "Hit the cashier cage of the Diamond Casino.", T_ARCADE, 100000, 2100000, 9000, 3, {"Keycards", "Getaway", "Finale"}},
    {"The Cayo Perico Heist", "Infiltrate El Rubio's compound from the Kosatka.", T_KOSATKA, 25000, 1900000, 9000, 6, {"Gather Intel", "Longfin", "Fingerprint Cloner", "Plasma Cutter", "Weapon Loadout", "Finale"}},
    {"The Kortz Center Heist", "Steal the masterpiece from the Kortz Center exhibition.", -1, 100000, 1600000, 8000, 3, {"Blueprints", "Cutting Tools", "Finale"}},
};
static bool g_heistTest = false;   // heiststart: no property needed
static bool g_heistRetry = false;   // a Quick Restart: the setup's fee is already paid
static int g_heistRun = -1;         // the heist whose job is being played
static int g_heistDiff = 1;         // the lobby's difficulty: 0 Easy, 1 Normal, 2 Hard
// the take at the difficulty chosen: Online's easy pays half, hard a quarter more
static int HeistTake(int h) { return HEISTS[h].payout * (g_heistDiff == 0 ? 50 : g_heistDiff == 2 ? 125 : 100) / 100; }
#include "HeistElite.inc"
static std::string g_myName;   // our player name in LocalOnline (fetched when first needed)
#include "HeistCuts.inc"
static bool HeistUnlocked(int h, std::string &why) {
    int need = HEISTS[h].needType;
    if (need == -1 || g_heistTest) return true;
    for (auto &o : g_props) {
        int i = FindProp(o);
        if (i < 0) continue;
        if (need == -2 && (PROPS[i].type == T_APT || PROPS[i].type == T_HOUSE || PROPS[i].type == T_MANSION)) return true;
        if (PROPS[i].type == need) return true;
    }
    why = need == -2 ? "Needs a high-end apartment or house." : std::string("Needs: ") + TYPES[need].label;
    return false;
}
static void HeistStageDone(int h, bool finale) {
    int stDone = g_heistStage[h];
    HeistAwardsStage(h);
    if (finale) {
        g_heistStage[h] = 0;
        g_heistReadyAt = g_playMin + 20;
        // the leader's cut: the take less the crew's (each member was paid its cut by the server), at least 15%
        int crew = 0;
        for (auto &n : Split(g_coop.members, ',')) if (!n.empty()) ++crew;
        int leaderPct = std::max(15, 100 - g_heistCut[h] * crew);
        int pay = HeistTake(h) * leaderPct / 100;
        // what the end screen shows: the first time, and at the end of the five in order the one-time bonuses
        bool first = h < 5 && !(g_ha.first >> h & 1);
        if (h < 5) g_ha.first |= 1 << h;
        bool order = false, loyal = false, master = false;
        if (h < 5 && h == g_ha.next) {
            ++g_ha.next;
            if (g_ha.next == 5) { order = !g_ha.broken; loyal = !g_ha.crewBroken; master = order && loyal && !g_ha.dead; }
        }
        int nowMs = Now();
        int extra = EliteLines(h, pay, leaderPct, g_elite.on ? nowMs - g_elite.startMs : 0, g_elite.allyStart ? nowMs - g_elite.allyStart : 0, g_elite.vehDamage, g_elite.allyDamage, g_mKills, g_elite.noose, first, order, loyal, master);
        Log("heist %s: elite time %d extract %d veh %.1f%% ally %.1f%% kills %d noose %d; first %d order %d loyal %d master %d; bonuses %d", HEISTS[h].name, g_elite.on ? nowMs - g_elite.startMs : 0, g_elite.allyStart ? nowMs - g_elite.allyStart : 0, g_elite.vehDamage, g_elite.allyDamage, g_mKills, (int)g_elite.noose, (int)first, (int)order, (int)loyal, (int)master, extra);
        g_elite.on = false;
        pay += extra;
        g_lastHeistPay = pay;
        AddCash(pay);
        GiveRP(HEISTS[h].rp, "heist complete");
        Log("heist %s: leader cut %d%% (%d crew at %d%%), with bonuses = %d", HEISTS[h].name, leaderPct, crew, g_heistCut[h], pay);
    } else {
        HeistEndScenes(h, stDone, false);
        g_heistStage[h]++;
        GiveRP(1500, "heist prep done");
        Shard("~g~PREP COMPLETE", std::string(HEISTS[h].name) + ": " + HEISTS[h].stageNames[g_heistStage[h] - 1]);
    }
    Save();
    if (finale) HeistEndScenes(h, HEISTS[h].stages - 1, true);
}
static Step Interior(Step s, const char *interiorId) {    // reaching the step teleports you inside
    auto prev = s.onDone;
    s.onDone = [interiorId, prev] { if (prev) prev(); if (const InteriorDef *d = FindInterior(interiorId)) TeleportInside(*d); };
    return s;
}
// The Fleeca Job's finale, as Online's: the bank held up, the keypad hacked, the vault open, a deposit box drilled for its cash,
// out with the police on you (Great Ocean Highway branch; points measured in game)
static std::vector<int> g_fleecaPeds;
static void FleecaHostages() {   // the staff and a customer, hands up
    static const struct { const char *model; float x, y, h; } P[] = {{"cs_bankman", -2961.1f, 485.9f, 90.f}, {"a_f_y_business_01", -2961.1f, 479.6f, 90.f}, {"a_m_y_business_02", -2964.2f, 481.5f, 300.f}};
    for (auto &p : P) {
        uint32_t m = Joaat(p.model);
        if (!LoadModel(m)) continue;
        int ped = N<int>(N_CREATE_PED, 4, m, p.x, p.y, 15.7f, p.h, 0, 0);
        N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m);
        if (!ped) continue;
        N(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, ped, 1);
        N(N_TASK_HANDS_UP, ped, -1, Me(), -1, 0);
        g_fleecaPeds.push_back(ped);
    }
}
// The Fleeca Job's first setup: a look inside before the job, no trouble (the doors open as for a customer)
static void FleecaScope(Mission &m) {
    Step in = Goto("Go into the ~y~Fleeca~s~ on the Great Ocean Highway.", V3(-2963.5f, 482.0f, 15.7f), 3.f);
    in.indoors = true;
    in.onStart = [] {
        HgDoorLock("v_ilev_gb_teldr", -2960.176f, 479.01f, 15.97f, false);
        HgDoorLock("v_ilev_genbankdoor1", -2965.7f, 481.6f, 15.9f, false);
        HgDoorLock("v_ilev_genbankdoor2", -2965.7f, 484.1f, 15.9f, false);
    };
    in.onDone = [] { Notify("Lester: \"Take a good look at the vault door. Quietly.\""); };
    m.steps.push_back(in);
    Step look = Goto("Scope out the ~y~vault door~s~ in the back.", V3(-2957.0f, 481.0f, 15.7f), 1.5f);
    look.indoors = true;
    look.onDone = [] { Notify("Lester: \"A keypad and a deposit room. I can work with that. Leave before they notice.\""); };
    m.steps.push_back(look);
    Step out = Goto("Leave the ~y~bank~s~.", V3(-2968.5f, 482.5f, 15.0f), 4.f);
    out.indoors = true;
    m.steps.push_back(out);
}
// The Pacific Standard Job's finale, as Online's: the bank held up, thermal charges through the barred gates, the vault door
// hacked, the trolleys emptied (the take), out with the police on you. The real bank of the map; points measured in game.
static void GetawayCar(const char *model, float x, float y, float z, float h);
static void PacificHostages() {
    static const struct { const char *model; float x, y, h; } P[] = {{"s_m_m_security_01", 243.f, 226.f, 160.f}, {"a_f_y_business_01", 249.f, 228.f, 160.f}, {"a_m_y_business_02", 237.f, 219.f, 340.f}, {"cs_bankman", 247.f, 229.5f, 160.f}};
    for (auto &p : P) {
        uint32_t m = Joaat(p.model);
        if (!LoadModel(m)) continue;
        int ped = N<int>(N_CREATE_PED, 4, m, p.x, p.y, 106.3f, p.h, 0, 0);
        N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m);
        if (!ped) continue;
        N(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, ped, 1);
        N(N_TASK_HANDS_UP, ped, -1, Me(), -1, 0);
        g_fleecaPeds.push_back(ped);
    }
}
static void PacificFinale(Mission &m, int payout) {
    static const Vec3 FRONT_A = V3(231.512f, 216.518f, 106.405f), FRONT_B = V3(232.605f, 214.158f, 106.405f);
    static const Vec3 GATE1 = V3(256.312f, 220.658f, 106.43f), GATE2 = V3(262.198f, 222.519f, 106.43f);
    static const Vec3 VAULT = V3(255.228f, 223.976f, 102.393f), SAFE1 = V3(251.858f, 221.065f, 101.832f), SAFE2 = V3(261.3f, 214.505f, 101.832f);
    Step in = Goto("Go into the ~y~Pacific Standard~s~.", V3(243.f, 222.f, 106.3f), 5.f);
    in.indoors = true;
    in.onStart = [] {
        HgDoorLock("hei_prop_hei_bankdoor_new", FRONT_A.x, FRONT_A.y, FRONT_A.z, false);
        HgDoorLock("hei_prop_hei_bankdoor_new", FRONT_B.x, FRONT_B.y, FRONT_B.z, false);
        HgDoorLock("hei_v_ilev_bk_gate_pris", GATE1.x, GATE1.y, GATE1.z, true);       // only the charges open these
        HgDoorLock("hei_v_ilev_bk_gate2_pris", GATE2.x, GATE2.y, GATE2.z, true);
        HgDoorLock("hei_v_ilev_bk_safegate_pris", SAFE1.x, SAFE1.y, SAFE1.z, true);
        HgDoorLock("hei_v_ilev_bk_safegate_pris", SAFE2.x, SAFE2.y, SAFE2.z, true);
    };
    in.onDone = [] { PacificHostages(); Notify("Lester: \"Keep them calm. The barred gates are past the counter: burn through them.\""); };
    m.steps.push_back(in);
    m.steps.push_back(PlantAt("Plant a ~y~thermal charge~s~ on the first gate.", V3(257.16f, 219.54f, 106.3f), 340.f, "hei_v_ilev_bk_gate_pris", GATE1, 70.f));
    m.steps.push_back(PlantAt("Plant a ~y~thermal charge~s~ on the second gate.", V3(261.2f, 222.2f, 106.3f), 250.f, "hei_v_ilev_bk_gate2_pris", GATE2, 340.f));
    Step hack = HackAt("~y~Hack~s~ the vault door's keypad.", V3(253.3f, 227.5f, 101.68f), 160.f);
    hack.onDone = [] {
        HgDoorTurn("v_ilev_bk_vaultdoor", VAULT.x, VAULT.y, VAULT.z, 70.f);
        Sound("OPENING", "MP_PROPERTIES_ELEVATOR_DOORS");
        AlarmStart("BIG_SCORE_HEIST_VAULT_ALARMS");
        EliteAlarm();
        Notify("Lester: \"The vault's open and the alarm's gone. Burn the inner gates and grab what you can, the cops are on their way.\"");
    };
    m.steps.push_back(hack);
    m.steps.push_back(PlantAt("Plant a ~y~thermal charge~s~ on the vault's gate.", V3(253.19f, 221.36f, 101.68f), 160.f, "hei_v_ilev_bk_safegate_pris", SAFE1, 70.f));
    m.steps.push_back(LootAt("Grab the ~g~cash~s~ on the trolley.", V3(257.44f, 215.07f, 101.68f), 160.f, payout / 4, 10));
    m.steps.push_back(PlantAt("Plant a ~y~thermal charge~s~ on the deposit room's gate.", V3(260.99f, 215.84f, 101.68f), 250.f, "hei_v_ilev_bk_safegate_pris", SAFE2, 160.f));
    m.steps.push_back(LootAt("Grab the ~g~cash~s~ on the trolley.", V3(262.34f, 213.52f, 101.68f), 160.f, payout * 3 / 8, 12));
    m.steps.push_back(LootAt("Grab the ~g~cash~s~ on the last trolley.", V3(263.45f, 216.05f, 101.68f), 340.f, payout - payout / 4 - payout * 3 / 8, 12));
    Step out = Goto("Get out of the ~y~bank~s~.", V3(225.5f, 212.5f, 105.5f), 4.f);
    out.indoors = true; out.wanted = 4;
    out.onStart = [] { GetawayCar("lectro", 221.5f, 207.5f, 105.5f, 250.f); };
    m.steps.push_back(out);
    m.steps.push_back(Escape("Lose the ~r~cops~s~."));
    m.onCleanup = [] {
        HgDoorTurn("v_ilev_bk_vaultdoor", VAULT.x, VAULT.y, VAULT.z, 160.f);
        HgDoorTurn("hei_v_ilev_bk_gate_pris", GATE1.x, GATE1.y, GATE1.z, 340.f);
        HgDoorTurn("hei_v_ilev_bk_gate2_pris", GATE2.x, GATE2.y, GATE2.z, 250.f);
        HgDoorTurn("hei_v_ilev_bk_safegate_pris", SAFE1.x, SAFE1.y, SAFE1.z, 160.f);
        HgDoorTurn("hei_v_ilev_bk_safegate_pris", SAFE2.x, SAFE2.y, SAFE2.z, 250.f);
        HgDoorLock("hei_prop_hei_bankdoor_new", FRONT_A.x, FRONT_A.y, FRONT_A.z, true);
        HgDoorLock("hei_prop_hei_bankdoor_new", FRONT_B.x, FRONT_B.y, FRONT_B.z, true);
        for (int &p : g_fleecaPeds) ForgetEntity(p);
        g_fleecaPeds.clear();
    };
}
static void GetawayCar(const char *model, float x, float y, float z, float h) {   // waiting at the way out
    uint32_t vm = Joaat(model);
    if (!LoadModel(vm)) return;
    int v = N<int>(N_CREATE_VEHICLE, vm, x, y, z, h, 0, 0, 0);
    N(N_SET_MODEL_AS_NO_LONGER_NEEDED, vm);
    if (!v) return;
    N(N_SET_ENTITY_AS_MISSION_ENTITY, v, 1, 1);
    N(N_SET_VEHICLE_ON_GROUND_PROPERLY, v, 5.f);
    g_mCars.push_back(v);
    g_mPedBlips.push_back(AddBlip(v, 225, 3, "Getaway"));
}
// The Prison Break's finale: the gate controls hacked, through the real gates to the yard, out with Rashkovsky
static void PrisonFinale(Mission &m) {
    static const Vec3 G1 = V3(1844.998f, 2604.813f, 44.638f), G2 = V3(1818.543f, 2604.813f, 44.611f);
    Step g = Goto("Get to the ~y~prison gate~s~.", V3(1856.f, 2607.5f, 45.67f), 6.f);
    g.indoors = true;
    m.steps.push_back(g);
    Step hack = HackAt("~y~Hack~s~ the gate's control box.", V3(1847.1f, 2605.1f, 45.67f), 90.f);
    hack.onDone = [] {
        HgDoorSlide("prop_gate_prison_01", G1.x, G1.y, G1.z, 0.f, 12.f);
        HgDoorSlide("prop_gate_prison_01", G2.x, G2.y, G2.z, 0.f, 12.f);
        Sound("OPENING", "MP_PROPERTIES_ELEVATOR_DOORS");
        Notify("Lester: \"Gates are open. Get to the yard, Rashkovsky's waiting.\"");
    };
    m.steps.push_back(hack);
    Step y = Goto("Find ~b~Rashkovsky~s~ in the yard.", V3(1691.0f, 2565.0f, 45.6f), 3.f);
    y.enemies = 8; y.enemyModel = "s_m_m_prisguard_01"; y.enemyWeapon = "weapon_pistol"; y.wanted = 3; y.indoors = true;
    m.steps.push_back(y);
    Step e = Escape("Escape the prison with Rashkovsky and lose the ~r~cops~s~."); e.ally = "s_m_y_prisoner_01";
    m.steps.push_back(e);
    m.steps.push_back(Deliver("Take Rashkovsky to the ~y~Sandy Shores airfield~s~.", V3(1733.f, 3291.f, 41.1f), false));
    m.onCleanup = [] {
        HgDoorSlide("prop_gate_prison_01", G1.x, G1.y, G1.z, 0.f, 0.f);
        HgDoorSlide("prop_gate_prison_01", G2.x, G2.y, G2.z, 0.f, 0.f);
    };
}
static void FleecaFinale(Mission &m) {
    Step in = Goto("Go into the ~y~Fleeca~s~ bank.", V3(-2963.5f, 482.0f, 15.7f), 3.f);
    in.indoors = true;
    in.onStart = [] {   // the bank's doors let you in
        HgDoorLock("v_ilev_gb_teldr", -2960.176f, 479.01f, 15.97f, false);
        HgDoorLock("v_ilev_genbankdoor1", -2965.7f, 481.6f, 15.9f, false);
        HgDoorLock("v_ilev_genbankdoor2", -2965.7f, 484.1f, 15.9f, false);
    };
    in.onDone = [] { FleecaHostages(); Notify("Lester: \"Keep the staff calm. The keypad is by the vault.\""); };
    m.steps.push_back(in);
    Step hack = HackAt("~y~Hack~s~ the keypad by the vault door.", V3(-2957.0f, 481.0f, 15.7f), 0.f);
    hack.onDone = [] {
        HgDoorTurn("hei_prop_heist_sec_door", -2958.539f, 482.271f, 15.836f, 267.5f);
        Sound("OPENING", "MP_PROPERTIES_ELEVATOR_DOORS");
    };
    m.steps.push_back(hack);
    Step drill = DrillAt("~y~Drill~s~ the safety deposit box.", V3(-2958.1f, 485.0f, 15.7f), 90.f);
    drill.onDone = [] {   // the box's cash is yours, and that trips the alarm
        Sound("PICK_UP", "HUD_FRONTEND_DEFAULT_SOUNDSET");
        g_mTake = HeistTake(0);
        N(N_SET_PLAYER_WANTED_LEVEL, Player(), 3, 0); N(N_SET_PLAYER_WANTED_LEVEL_NOW, Player(), 0);
        Notify("Lester: \"You've got the cash. The alarm's tripped: get out of there.\"");
    };
    m.steps.push_back(drill);
    Step out = Goto("Get out of the ~y~bank~s~.", V3(-2968.5f, 482.5f, 15.0f), 4.f);
    out.indoors = true;
    out.onStart = [] { GetawayCar("kuruma2", -2976.f, 482.f, 15.2f, 355.f); };
    m.steps.push_back(out);
    m.steps.push_back(Escape("Lose the ~r~cops~s~."));
    m.onCleanup = [] {
        HgDoorTurn("hei_prop_heist_sec_door", -2958.539f, 482.271f, 15.836f, 357.5f);
        for (int &p : g_fleecaPeds) ForgetEntity(p);
        g_fleecaPeds.clear();
    };
}
static Step Land(const std::string &t, Vec3 p, float r = 30.f) { Step d = Deliver(t, p); d.radius = r; d.snapRoad = false; return d; }
static Step Air(Step s) { s.indoors = true; return s; }   // stolen where it stands
// The Cayo Perico Heist's finale, in Online's own places: through the main gate, up to El Rubio's office, down his lift to
// the vault in the basement, the target out of its glass case, what's in the stores, and off the island by boat

static const Vec3 CAYO_DOCK = V3(4940.f, -5180.f, 2.6f), CAYO_BOAT = V3(4931.f, -5171.f, 0.6f);   // the main dock
static int g_cayoTarget = 0;
static void CayoGates(bool open) {   // the gatehouse: both pairs swing inwards
    HgDoorTurn("h4_prop_h4_gate_l_03a", 4984.134f, -5709.249f, 20.781f, open ? 318.2f : 228.2f);
    HgDoorTurn("h4_prop_h4_gate_r_03a", 4981.012f, -5712.747f, 20.781f, open ? 138.2f : 228.2f);
    HgDoorTurn("h4_prop_h4_gate_l_03a", 4987.587f, -5718.635f, 20.781f, open ? 318.2f : 48.2f);
    HgDoorTurn("h4_prop_h4_gate_r_03a", 4990.681f, -5715.106f, 20.781f, open ? 139.3f : 49.3f);
}
static void CayoGuards(const float (*at)[3], int n) {
    HostileGroup();
    uint32_t pm = Joaat("g_m_m_cartelguards_01"), wm = Joaat("weapon_assaultrifle");
    if (!LoadModel(pm)) return;
    if (g_heistDiff != 1) n = std::max(1, n * (g_heistDiff == 2 ? 4 : 2) / 3);
    for (int i = 0; i < n; ++i) { const float *p = at[i]; if (!p[0]) break; SpawnEnemy(pm, wm, p[0], p[1], p[2]); }
    N(N_SET_MODEL_AS_NO_LONGER_NEEDED, pm);
}
static void CayoFade(float x, float y, float z, float h) {   // the lift
    N(N_DO_SCREEN_FADE_OUT, 400); Wait(500);
    Sound("CLOSING", "MP_PROPERTIES_ELEVATOR_DOORS");
    N(N_SET_ENTITY_COORDS_NO_OFFSET, Me(), x, y, z, 0, 0, 0); N(N_SET_ENTITY_HEADING, Me(), h);
    N(N_SET_GAMEPLAY_CAM_RELATIVE_HEADING, 0.f);
    Wait(1200);
    Sound("OPENING", "MP_PROPERTIES_ELEVATOR_DOORS");
    N(N_DO_SCREEN_FADE_IN, 500);
}
static void CayoFinale(Mission &m, int payout) {
    static const float YARD[][3] = {{4996.f, -5726.f, 20.9f}, {5000.f, -5736.f, 20.9f}, {5004.f, -5742.f, 20.9f}, {4998.f, -5745.f, 20.9f}, {5003.f, -5753.f, 20.9f}, {5014.f, -5753.f, 25.3f}, {5009.f, -5757.f, 29.8f}, {4990.f, -5735.f, 20.9f}, {}, {}, {}};
    static const float CELLAR[][3] = {{5004.f, -5749.f, 15.5f}, {5000.5f, -5745.f, 15.5f}, {5005.5f, -5743.5f, 15.5f}, {}, {}};
    static const Vec3 VGATE = V3(5007.620f, -5753.608f, 15.573f);
    Step go = Goto("Go ashore and get to ~y~El Rubio's compound~s~.", V3(4972.f, -5703.f, 19.9f), 9.f);
    go.indoors = true;
    go.onStart = [] { TravelCayo(4300.f, -5900.f, 0.5f, 40.f, "longfin"); };
    go.enemies = 5; go.enemyModel = "g_m_m_cartelguards_01"; go.enemyWeapon = "weapon_assaultrifle";
    go.onDone = [] { Notify("Pavel: \"That is the main gate, kapitan. A charge will open it.\""); };
    m.steps.push_back(go);
    Step gate = PlantAt("Plant a ~y~charge~s~ on the main gate.", V3(4981.95f, -5710.45f, 19.9f), 228.f, "h4_prop_h4_gate_l_03a", V3(4984.134f, -5709.249f, 20.781f), 318.2f);
    gate.onDone = [] { CayoGates(true); CayoGuards(YARD, 8); };
    m.steps.push_back(gate);
    Step office = Goto("Fight your way up to ~y~El Rubio's office~s~, on the top floor.", V3(5008.6f, -5752.0f, 28.84f), 3.f);
    office.indoors = true;
    office.onDone = [] { Notify("Pavel: \"His private lift goes to the vault. The cloner will do the fingerprints.\""); };
    m.steps.push_back(office);
    Step lift = HackAt("~y~Hack~s~ the fingerprint lock of the lift.", V3(5011.0f, -5750.5f, 28.84f), 328.f);
    lift.onDone = [] { CayoFade(5011.5f, -5747.3f, 15.48f, 150.f); CayoGuards(CELLAR, 3); };
    m.steps.push_back(lift);
    Step vault = PlantAt("Cut through the ~y~vault's gate~s~.", V3(5008.86f, -5753.33f, 15.48f), 148.f, "h4_prop_h4_gate_05a", VGATE, 238.2f);
    vault.onStart = [] {
        uint32_t tm = Joaat("h4_prop_h4_art_pant_01a");
        if (!g_cayoTarget && LoadModel(tm)) {
            g_cayoTarget = N<int>(N_CREATE_OBJECT_NO_OFFSET, tm, 5006.323f, -5756.833f, 15.52f, 0, 0, 0);
            if (g_cayoTarget) { N(N_SET_ENTITY_HEADING, g_cayoTarget, 148.2f); N(N_FREEZE_ENTITY_POSITION, g_cayoTarget, 1); }
            N(N_SET_MODEL_AS_NO_LONGER_NEEDED, tm);
        }
    };
    m.steps.push_back(vault);
    Step cut = DrillAt("Cut the ~y~Panther Statue~s~ out of its glass case.", V3(5006.85f, -5755.95f, 15.48f), 148.f);
    cut.onDone = [payout] {
        if (g_cayoTarget) DeleteEntity(g_cayoTarget);
        Sound("PICK_UP", "HUD_FRONTEND_DEFAULT_SOUNDSET");
        g_mTake = payout * 7 / 10;
        Notify("Pavel: \"The panther! Now fill the bags, there is cash in the vault too.\"");
    };
    m.steps.push_back(cut);
    m.steps.push_back(LootAt("Grab the ~g~cash~s~ on the trolley.", V3(5004.2f, -5754.3f, 15.48f), 58.f, payout * 3 / 20, 10));
    m.steps.push_back(LootAt("Grab the ~g~cash~s~ on the last trolley.", V3(5009.8f, -5757.0f, 15.48f), 238.f, payout - payout * 7 / 10 - payout * 3 / 20, 10));
    Step up = Goto("Go back to the ~y~lift~s~.", V3(5011.5f, -5747.3f, 15.48f), 1.3f);
    up.indoors = true;
    up.onDone = [] { CayoFade(5010.6f, -5751.2f, 28.84f, 150.f); AlarmStart("BIG_SCORE_HEIST_VAULT_ALARMS"); CayoGuards(YARD, 7); Notify("Pavel: \"They know! Out through the main gate, kapitan.\""); };
    m.steps.push_back(up);
    Step out = Goto("Get out through the ~y~main gate~s~.", V3(4972.f, -5703.f, 19.9f), 7.f);
    out.indoors = true;
    out.onStart = [] { GetawayCar("winky", 4968.f, -5698.f, 20.f, 45.f); };
    m.steps.push_back(out);
    Step boat = Goto("Get to the ~y~boat~s~ at the main dock.", CAYO_DOCK, 9.f);
    boat.indoors = true; boat.enemies = 5; boat.enemyModel = "g_m_m_cartelguards_01"; boat.enemyWeapon = "weapon_assaultrifle";
    boat.onStart = [] { GetawayCar("longfin", CAYO_BOAT.x, CAYO_BOAT.y, CAYO_BOAT.z, 45.f); };
    m.steps.push_back(boat);
    m.steps.push_back(Escape("Escape the island: get out to ~b~open sea~s~.", V3(4840.f, -5170.f, 0.f), 1800.f));
    m.onCleanup = [] {
        CayoGates(false);
        HgDoorTurn("h4_prop_h4_gate_05a", VGATE.x, VGATE.y, VGATE.z, 328.2f);
        if (g_cayoTarget) DeleteEntity(g_cayoTarget);
    };
}
static void HeistYacht(bool on) {
    for (const char *ipl : {"hei_yacht_heist", "hei_yacht_heist_Bar", "hei_yacht_heist_Bedrm", "hei_yacht_heist_Bridge", "hei_yacht_heist_enginrm", "hei_yacht_heist_Lounge", "hei_yacht_heist_LODLights", "hei_yacht_heist_DistantLights"})
        N(on ? N_REQUEST_IPL : N_REMOVE_IPL, ipl);
}
static void HeistCarrier(bool on) {
    for (const char *ipl : {"hei_carrier", "hei_carrier_int1", "hei_carrier_int2", "hei_carrier_int3", "hei_carrier_int4", "hei_carrier_int5", "hei_carrier_int6", "hei_carrier_DistantLights", "hei_carrier_LODLights"})
        N(on ? N_REQUEST_IPL : N_REMOVE_IPL, ipl);
}
static const Vec3 HEIST_WAREHOUSE = V3(3310.f, 5176.f, 19.6f), HEIST_SANDY = V3(1733.f, 3291.f, 41.1f), HEIST_MCKENZIE = V3(2133.f, 4783.f, 40.9f), LESTER_FACTORY = V3(716.8f, -962.0f, 30.4f);
// Series A Funding: the setups end at Trevor's warehouse by El Gordo Lighthouse
static void SeriesA(Mission &m, int st) {
    switch (st) {
    case 0: {   // Coke: the dealers' yacht off Del Perro
        Step b = Goto("Take the ~b~dinghy~s~ to the ~y~yacht~s~ off Del Perro.", V3(-2043.f, -1031.f, 2.f), 35.f);
        b.indoors = true;
        b.onStart = [] { HeistYacht(true); GetawayCar("dinghy", -1890.f, -1240.f, 0.6f, 300.f); };
        b.onDone = [] { Teleport(-2045.8f, -1031.2f, 12.2f, 240.f); };
        m.steps.push_back(b);
        m.steps.push_back(KillAll("Clear the ~r~dealers~s~ off the yacht.", V3(-2045.8f, -1031.2f, 12.f), 8, "g_m_y_mexgoon_01", "weapon_microsmg"));
        Step c = Pickup("Steal the ~g~coke~s~.", V3(-2050.f, -1031.f, 12.f), 1, "prop_drug_package"); c.indoors = true;
        m.steps.push_back(c);
        Step e = Escape("Get away and lose the ~r~cops~s~."); e.wanted = 2;
        m.steps.push_back(e);
        m.steps.push_back(Goto("Take the coke to the ~y~warehouse~s~ at El Gordo Lighthouse.", HEIST_WAREHOUSE, 8.f));
        m.onCleanup = [] { HeistYacht(false); };
        break;
    }
    case 1: {   // Trash Truck: the molly in the bins along its round
        static const float stops[4][3] = {{-100.f, -1590.f, 30.f}, {830.f, -1200.f, 26.f}, {750.f, -1650.f, 30.f}, {-40.f, -1100.f, 27.f}};
        static const char *const names[4] = {"Forum Drive", "Capital Boulevard", "Supply Street", "Vespucci Boulevard"};
        m.steps.push_back(Steal("Steal the ~g~Trashmaster~s~ from South L.S. Recycling.", V3(-350.f, -1540.f, 27.f), 0.f, "trash"));
        for (int i = 0; i < 4; ++i) {
            Vec3 at = V3(stops[i][0], stops[i][1], stops[i][2]);
            m.steps.push_back(Deliver(std::string("Drive to the bins on ~y~") + names[i] + "~s~.", at));
            Step p = Pickup("Collect the ~g~trash bags~s~.", at, 2, "prop_rub_binbag_sd_01");
            p.snapFoot = true;
            m.steps.push_back(Enemies(p, 3, "g_m_y_ballaeast_01", "weapon_pistol"));
        }
        Step d = Deliver("Take the Trashmaster to the ~y~warehouse~s~.", HEIST_WAREHOUSE); d.chasers = 2;
        m.steps.push_back(d);
        break;
    }
    case 2: {   // Bikers: the Lost's vans at Stab City
        m.steps.push_back(Enemies(Steal("Steal the ~g~Gang Burrito~s~ from the Lost at Stab City.", V3(70.f, 3730.f, 39.7f), 0.f, "gburrito"), 8, "g_m_y_lost_01", "weapon_sawnoffshotgun"));
        Step d = Deliver("Take the meds to the ~y~warehouse~s~.", HEIST_WAREHOUSE); d.chasers = 2;
        m.steps.push_back(d);
        break;
    }
    case 3: {   // Weed: the Ballas' Benson at the Paleto sawmill
        m.steps.push_back(Enemies(Steal("Steal the ~g~Benson~s~ from the Ballas at the Paleto sawmill.", V3(-560.f, 5280.f, 70.f), 0.f, "benson"), 8, "g_m_y_ballaorig_01", "weapon_microsmg"));
        Step d = Deliver("Take the weed to the ~y~warehouse~s~.", HEIST_WAREHOUSE); d.chasers = 2;
        m.steps.push_back(d);
        break;
    }
    case 4: {   // Steal Meth: the tanker at O'Neil Ranch
        Step g = Goto("Go to ~y~O'Neil Ranch~s~.", V3(2430.f, 4970.f, 46.f), 30.f);
        m.steps.push_back(g);
        m.steps.push_back(KillAll("Clear the ~r~meth dealers~s~.", V3(2430.f, 4970.f, 46.f), 8, "a_m_m_hillbilly_01", "weapon_pumpshotgun"));
        m.steps.push_back(Steal("Steal the ~g~tanker~s~.", V3(2425.f, 4990.f, 46.f), 45.f, "phantom"));
        Step d = Deliver("Take the tanker to ~y~Trevor's meth lab~s~.", V3(1395.f, 3613.f, 34.9f));
        d.onStart = [] {
            uint32_t tm = Joaat("tanker");
            if (!g_mVeh || !LoadModel(tm)) return;
            Vec3 p = Pos(g_mVeh);
            float hd = N<float>(N_GET_ENTITY_HEADING, g_mVeh), a = hd * 3.14159f / 180.f;
            int t = N<int>(N_CREATE_VEHICLE, tm, p.x + std::sin(a) * 9.f, p.y - std::cos(a) * 9.f, p.z, hd, 0, 0, 0);
            N(N_SET_MODEL_AS_NO_LONGER_NEEDED, tm);
            if (!t) return;
            N(N_SET_ENTITY_AS_MISSION_ENTITY, t, 1, 1);
            N(N_SET_VEHICLE_ON_GROUND_PROPERLY, t, 5.f);
            N(N_ATTACH_VEHICLE_TO_TRAILER, g_mVeh, t, 1.f);
            g_mCars.push_back(t);
        };
        m.steps.push_back(d);
        break;
    }
    default: {  // the finale: hold the warehouse, then the Mule to Trevor
        Step g = Goto("Get to the ~y~warehouse~s~ at El Gordo Lighthouse.", HEIST_WAREHOUSE, 15.f);
        m.steps.push_back(g);
        // the waves: 76 attackers, enough for the Elite Challenge's 75 kills; the crew re-arms between them
        struct W { const char *t, *model, *weapon; int n; };
        static const W WAVES[] = {
            {"Defend the warehouse from the ~r~attackers~s~.", "g_m_y_mexgoon_02", "weapon_microsmg", 14},
            {"Hold your position: more ~r~attackers~s~ are coming.", "g_m_y_lost_02", "weapon_pistol", 16},
            {"They're coming from the road: keep the ~r~attackers~s~ off the warehouse.", "g_m_y_mexgoon_02", "weapon_smg", 16},
            {"More ~r~attackers~s~. Don't let them near the product.", "g_m_y_lost_02", "weapon_microsmg", 16},
            {"The last of the ~r~attackers~s~.", "g_m_y_mexgoon_02", "weapon_assaultrifle", 14},
        };
        for (const W &w : WAVES) {
            Step k = KillAll(w.t, HEIST_WAREHOUSE, w.n, w.model, w.weapon);
            k.onDone = [] { N(N_SET_PED_ARMOUR, Me(), 100); };
            m.steps.push_back(k);
        }
        m.steps.push_back(Steal("Get in the ~g~Mule~s~.", HEIST_WAREHOUSE, 0.f, "mule"));
        Step d = Deliver("Take the product to ~y~Trevor~s~ at the Sandy Shores airfield.", HEIST_SANDY); d.chasers = 3;
        m.steps.push_back(d);
        break;
    }
    }
}
// whether a heist job can start now: unlocked, and not too soon after the last finale (Lester's cooldown)
static bool HeistCanStart(int h) {
    std::string why;
    if (!HeistUnlocked(h, why)) { Notify("~r~" + why); return false; }
    if (g_playMin < g_heistReadyAt) { Notify("Lester: \"Lay low for a while. Next job in " + std::to_string(g_heistReadyAt - g_playMin) + " minutes.\""); return false; }
    return true;
}
static void StartHeist(int h) {
    if (!HeistCanStart(h)) return;
    int st = g_heistStage[h];
    bool finale = st == HEISTS[h].stages - 1;
    if (st == 0 && !g_heistTest && !g_heistRetry) { PayWhat what("heist setup (job)"); if (!Pay(HEISTS[h].fee)) return; }
    Mission m;
    m.corona = true; m.resultCash = finale ? HeistTake(h) : 0; m.resultRp = finale ? HEISTS[h].rp : 1500;   // the results board at the end
    m.name = std::string(HEISTS[h].name) + (finale ? "" : std::string(": ") + HEISTS[h].stageNames[st]);
    for (auto &c : m.name) c = (char)toupper((unsigned char)c);
    m.timeLimitMs = 30 * 60000;
    Vec3 safe = Safehouse();
    int k = Rand((int)(sizeof PARKING / sizeof *PARKING));
    Vec3 park = V3(PARKING[k][0], PARKING[k][1], PARKING[k][2]);
    float parkH = PARKING[k][3];
    auto prep = [&](Step s, int enemies, int gang) { s.snapFoot = s.type == S_PICKUP || s.type == S_GOTO; return Enemies(s, enemies, GANGS[gang][0], GANGS[gang][1]); };
    switch (h) {
    case 0:   // Fleeca
        if (st == 0) FleecaScope(m);
        else if (st == 1) { m.steps.push_back(Enemies(Steal("Steal the ~g~armored Kuruma~s~.", park, parkH, "kuruma2"), 6, "g_m_y_mexgoon_01", "weapon_microsmg"));
                            Step take = Deliver("Take it to your ~y~safehouse~s~.", safe); take.chasers = 2; m.steps.push_back(take); m.keepVehicle = true; }
        else FleecaFinale(m);
        break;
    case 1:   // Prison break
        if (st == 0) { m.steps.push_back(Enemies(Air(Steal("Steal the ~g~Velum~s~ at McKenzie Airfield.", HEIST_MCKENZIE, 290.f, "velum2")), 6, "g_m_y_mexgoon_01", "weapon_microsmg"));
                       m.steps.push_back(Land("Fly it to the ~y~hangar~s~ at Sandy Shores.", HEIST_SANDY)); }
        else if (st == 1) { m.steps.push_back(Enemies(Steal("Hijack the ~g~prison bus~s~ in the Grand Senora Desert.", V3(1500.f, 2700.f, 37.f), 0.f, "pbus"), 5, "s_m_y_cop_01", "weapon_pistol"));
                            Step e = Escape("Lose the ~r~cops~s~."); e.wanted = 3; m.steps.push_back(e);
                            m.steps.push_back(Deliver("Store the bus near ~y~Sandy Shores~s~.", HEIST_SANDY)); }
        else if (st == 2) { m.steps.push_back(Enemies(Steal("Steal the ~g~Casco~s~ from the cargo ship's dock.", V3(1180.f, -3110.f, 5.9f), 0.f, "casco"), 4, "s_m_y_cop_01", "weapon_pistol"));
                            m.steps.push_back(Deliver("Take the Casco to the ~y~drop-off~s~.", safe));
                            Step p = Pickup("Get the ~g~transfer schedule~s~ at Mission Row police station.", V3(440.f, -982.f, 30.7f), 1, "prop_cs_documents_01"); p.snapFoot = true;
                            m.steps.push_back(p);
                            Step e = Escape("Lose the ~r~cops~s~."); e.wanted = 3; m.steps.push_back(e);
                            m.steps.push_back(Goto("Bring the schedule to the ~y~planning room~s~.", safe, 5.f)); }
        else if (st == 3) { Step p = Pickup("Collect the ~g~deposition~s~ at City Hall.", V3(240.f, -400.f, 47.f), 1, "prop_cs_documents_01"); p.snapFoot = true;
                            m.steps.push_back(Enemies(p, 3, "s_m_m_security_01", "weapon_pistol"));
                            Step e = Escape("Lose the ~r~cops~s~."); e.wanted = 2; m.steps.push_back(e);
                            m.steps.push_back(Goto("Go to ~y~Popov's mansion~s~ in Richman Glen.", V3(-1525.f, 80.f, 56.f), 40.f));
                            m.steps.push_back(KillAll("Eliminate ~r~Popov~s~ and his guards.", V3(-1525.f, 80.f, 56.f), 7, "s_m_m_highsec_01", "weapon_carbinerifle"));
                            m.steps.push_back(Goto("Deliver the deposition to the ~y~planning room~s~.", safe, 5.f)); }
        else {
            PrisonFinale(m);
        }
        break;
    case 2:   // Humane labs
        if (st == 0) { m.steps.push_back(Goto("Go to the ~y~meeting~s~ downtown.", V3(100.f, -730.f, 45.f), 25.f));
                       m.steps.push_back(KillAll("Eliminate the ~r~agents~s~.", V3(100.f, -730.f, 45.f), 6, "s_m_m_fibsec_01", "weapon_carbinerifle"));
                       Step c = Pickup("Collect the ~g~briefcase~s~ with the key codes.", V3(100.f, -730.f, 45.f), 1, "prop_ld_case_01"); c.snapFoot = true;
                       m.steps.push_back(c);
                       Step g = Goto("Take it to the ~y~planning room~s~.", safe, 5.f); g.wanted = 2;
                       m.steps.push_back(g); }
        else if (st == 1) { m.steps.push_back(Enemies(Steal("Steal the ~g~Insurgent~s~ from the test site at the Davis Quartz quarry.", V3(2950.f, 2790.f, 41.f), 0.f, "insurgent"), 8, "s_m_y_blackops_01", "weapon_carbinerifle"));
                            Step d = Deliver("Take it to the ~y~drop-off~s~.", safe); d.chasers = 2; m.steps.push_back(d); m.keepVehicle = true; }
        else if (st == 2) { Step b = Goto("Take the ~b~dinghy~s~ to the ~y~USS Luxington~s~.", V3(3050.f, -4600.f, 2.f), 70.f);
                            b.indoors = true;
                            b.onStart = [] { HeistCarrier(true); GetawayCar("dinghy", 1320.f, -3350.f, 0.6f, 150.f); };
                            b.onDone = [] { Teleport(3016.5f, -4534.f, 15.8f, 180.f); };
                            m.steps.push_back(b);
                            m.steps.push_back(Enemies(Air(Steal("Steal the ~g~Hydra~s~ with the EMP.", V3(3044.f, -4640.f, 15.4f), 20.f, "hydra")), 6, "s_m_y_marine_01", "weapon_carbinerifle"));
                            m.steps.push_back(Land("Fly it to the ~y~drop-off~s~.", HEIST_SANDY, 40.f));
                            m.onCleanup = [] { HeistCarrier(false); }; }
        else if (st == 3) { m.steps.push_back(Enemies(Steal("Steal the ~g~Valkyrie~s~ from Merryweather at the Naval Port.", V3(490.f, -3220.f, 6.1f), 0.f, "valkyrie"), 8, "s_m_y_blackops_01", "weapon_carbinerifle"));
                            m.steps.push_back(Land("Take it to the ~y~drop-off~s~.", HEIST_MCKENZIE)); }
        else if (st == 4) { m.steps.push_back(Steal("Get in the ~g~Insurgent~s~ with the EMP.", park, parkH, "insurgent"));
                            Step d = Deliver("Drive it into the ~y~lab's bay~s~.", V3(3617.f, 3739.f, 28.7f));
                            d.enemies = 6; d.enemyModel = "s_m_y_blackops_01"; d.enemyWeapon = "weapon_carbinerifle";
                            m.steps.push_back(d);
                            m.steps.push_back(Escape("Leave the lab.", V3(3617.f, 3739.f, 0.f), 200.f)); }
        else {
            Step g = Goto("Break into ~y~Humane Labs~s~.", V3(3617.f, 3739.f, 28.7f), 8.f);
            g.enemies = 8; g.enemyModel = "s_m_y_blackops_01"; g.enemyWeapon = "weapon_carbinerifle";
            m.steps.push_back(g);
            Step d = HackAt("~y~Hack~s~ the lab's terminal.", V3(3536.7f, 3668.9f, 28.12f), 0.f);
            d.onDone = [] { N(N_SET_PLAYER_WANTED_LEVEL, Player(), 4, 0); N(N_SET_PLAYER_WANTED_LEVEL_NOW, Player(), 0); };
            m.steps.push_back(d);
            Step c = Pickup("Steal the ~g~compound~s~.", V3(3536.7f, 3666.5f, 28.1f), 1, "prop_ld_case_01"); c.indoors = true;
            m.steps.push_back(c);
            m.steps.push_back(Goto("Get out through the cooling tunnel to the ~y~beach~s~.", V3(3738.f, 3810.f, 5.f), 15.f));
            m.steps.push_back(Air(Steal("Board the ~g~Valkyrie~s~.", V3(3738.f, 3810.f, 5.f), 90.f, "valkyrie")));
            m.steps.push_back(Land("Fly to the ~y~meeting point~s~ at McKenzie Airfield.", HEIST_MCKENZIE));
        }
        break;
    case 3:   // Series A
        SeriesA(m, st);
        break;
    case 4:   // Pacific Standard
        if (st == 0) { m.steps.push_back(Steal("Steal the ~g~Post OP van~s~.", park, parkH, "boxville4"));
                       Step e = Escape("Lose the ~r~cops~s~."); e.wanted = 2; m.steps.push_back(e);
                       m.steps.push_back(Deliver("Take it to ~y~Lester's factory~s~.", LESTER_FACTORY)); }
        else if (st == 1) { Step g = Goto("Find ~y~Avi Schwartzman~s~ at the Paleto Bay pier.", V3(-275.f, 6638.f, 7.5f), 25.f);
                            m.steps.push_back(g);
                            m.steps.push_back(KillAll("Clear the ~r~cops~s~.", V3(-275.f, 6638.f, 7.5f), 6, "s_m_y_cop_01", "weapon_pistol"));
                            Step e = Escape("Get ~b~Avi~s~ out and lose the ~r~cops~s~.", V3(-275.f, 6638.f, 7.5f), 300.f); e.ally = "a_m_y_hipster_01"; e.wanted = 2;
                            m.steps.push_back(e);
                            m.steps.push_back(Goto("Take him to the ~y~drop-off~s~.", safe, 6.f)); }
        else if (st == 2) { m.steps.push_back(Enemies(Steal("Take the rival crew's ~g~van~s~ with the hacking rig in Vinewood.", V3(300.f, 200.f, 104.f), 0.f, "gburrito2"), 6, "g_m_y_korean_01", "weapon_microsmg"));
                            Step d = Deliver("Lose the rival crew and reach ~y~Lester's factory~s~.", LESTER_FACTORY); d.chasers = 3; m.steps.push_back(d); }
        else if (st == 3) { m.steps.push_back(Enemies(Steal("Hijack the ~g~Barracks~s~ from the Merryweather convoy near Grapeseed.", V3(1705.f, 4720.f, 42.1f), 0.f, "barracks"), 8, "s_m_y_blackops_01", "weapon_carbinerifle"));
                            Step d = Deliver("Escape Merryweather and reach the ~y~drop-off~s~.", safe); d.chasers = 3; m.steps.push_back(d); }
        else if (st == 4) { m.steps.push_back(Steal("Steal the ~g~Lectro~s~ at the Lost MC clubhouse.", V3(980.f, -110.f, 74.f), 0.f, "lectro"));
                            m.steps.push_back(Deliver("Store it near the ~y~Pacific Standard~s~.", V3(220.f, 200.f, 105.5f))); }
        else PacificFinale(m, HeistTake(h));
        break;
    case 5:   // Diamond Casino
        if (st == 0) { m.steps.push_back(prep(Pickup("Steal the ~g~vault keycards~s~.", PickSpot(HOSTILE_SPOTS), 1, "prop_cs_swipe_card"), 5, 3));
                       m.steps.push_back(Goto("Bring them to your ~y~Arcade~s~.", safe, 5.f)); }
        else if (st == 1) { m.steps.push_back(Steal("Steal the ~g~getaway car~s~.", park, parkH, "sultan2"));
                            m.steps.push_back(Deliver("Park it near the ~y~casino~s~.", V3(930.f, 30.f, 80.f))); m.keepVehicle = true; }
        else {
            m.steps.push_back(Interior(Goto("Walk into the ~y~Diamond Casino~s~.", V3(924.4f, 46.9f, 81.1f), 4.f), "casino"));
            Step d = HackAt("~y~Hack~s~ the lock of the ~y~cashier cage~s~.", V3(1117.8f, 219.9f, -49.44f), 90.f);
            d.enemies = 8; d.enemyModel = "s_m_m_highsec_01"; d.enemyWeapon = "weapon_smg";
            m.steps.push_back(d);
            m.steps.push_back(LootAt("Grab the ~g~cash~s~ on the trolley.", V3(1119.15f, 222.f, -49.44f), 90.f, HeistTake(h) / 2, 12));
            m.steps.push_back(LootAt("Grab the ~g~cash~s~ on the other trolley.", V3(1119.15f, 218.f, -49.44f), 90.f, HeistTake(h) - HeistTake(h) / 2, 12));
            Step out = Goto("Leave the ~y~casino~s~.", V3(1089.97f, 206.0f, -49.0f), 3.f);
            out.onDone = [] { Teleport(918.f, 51.f, 80.9f, 330.f); N(N_SET_PLAYER_WANTED_LEVEL, Player(), 4, 0); N(N_SET_PLAYER_WANTED_LEVEL_NOW, Player(), 0); };
            m.steps.push_back(out);
            m.steps.push_back(Escape("Lose the ~r~cops~s~."));
        }
        break;
    case 6:   // Cayo Perico
        if (st == 0) {
            Step go = Goto("Scout ~y~El Rubio's compound~s~ on Cayo Perico.", V3(4966.f, -5698.f, 20.f), 14.f);
            go.onStart = [] { TravelCayo(4300.f, -5300.f, 0.5f, 60.f, "longfin"); };
            m.steps.push_back(go);
            m.steps.push_back(Goto("Find a way out: scout the ~y~main dock~s~.", CAYO_DOCK, 10.f));
            m.steps.push_back(Escape("Get back to sea without being seen.", V3(4975.f, -5690.f, 0.f), 1200.f));
        } else if (st == 1) {
            m.steps.push_back(Air(Enemies(Steal("Steal the ~g~Longfin~s~ at the marina.", V3(-853.f, -1337.f, 0.6f), 110.f, "longfin"), 6, "g_m_m_armgoon_01", "weapon_microsmg")));
            m.steps.push_back(Land("Take it out to the ~y~Kosatka~s~.", V3(-2250.f, -1650.f, 0.f), 40.f));
        } else if (st == 2) { m.steps.push_back(prep(Pickup("Steal the ~g~fingerprint cloner~s~.", PickSpot(HOSTILE_SPOTS), 1, "prop_cs_hand_radio"), 5, 3));
                              m.steps.push_back(Goto("Bring it to the ~y~Del Perro pier~s~ (Kosatka pickup).", V3(-1600.f, -1050.f, 13.f), 6.f));
        } else if (st == 3) { m.steps.push_back(prep(Pickup("Steal the ~g~plasma cutter~s~.", PickSpot(HOSTILE_SPOTS), 1, "prop_tool_box_04"), 5, 5));
                              m.steps.push_back(Goto("Bring it to the ~y~Del Perro pier~s~ (Kosatka pickup).", V3(-1600.f, -1050.f, 13.f), 6.f));
        } else if (st == 4) { m.steps.push_back(prep(Pickup("Take the ~g~weapon crates~s~ from Merryweather.", PickSpot(HOSTILE_SPOTS), 2, "prop_box_guncase_02a"), 7, 4));
                              m.steps.push_back(Goto("Bring them to the ~y~Del Perro pier~s~ (Kosatka pickup).", V3(-1600.f, -1050.f, 13.f), 6.f));
        } else CayoFinale(m, HeistTake(h));
        break;
    case 7:   // Kortz Center
        if (st == 0) { m.steps.push_back(prep(Pickup("Steal the ~g~museum blueprints~s~.", PickSpot(HOSTILE_SPOTS), 1, "prop_cs_documents_01"), 5, 4));
                       m.steps.push_back(Goto("Bring them to your ~y~safehouse~s~.", safe, 5.f)); }
        else if (st == 1) { m.steps.push_back(Enemies(Steal("Steal the ~g~van with the cutting tools~s~.", park, parkH, "speedo"), 3, "g_m_m_armgoon_01", "weapon_carbinerifle"));
                            m.steps.push_back(Deliver("Take it to your ~y~safehouse~s~.", safe)); }
        else {
            m.steps.push_back(Interior(Goto("Get into the ~y~Kortz Center~s~.", V3(-2242.16f, 270.78f, 173.5f), 6.f), "kortz"));
            Step d = Hold("Cut the ~y~display case~s~.", V3(2606.f, 5903.f, -50.f), 35);
            d.enemies = 6; d.enemyModel = "s_m_m_security_01"; d.enemyWeapon = "weapon_pistol"; d.snapFoot = true;
            m.steps.push_back(d);
            Step out = Goto("Get out of the ~y~exhibition~s~.", V3(2603.17f, 5903.76f, -50.f), 3.f);
            out.onDone = [] { Teleport(-2238.f, 265.f, 174.6f, 200.f); N(N_SET_PLAYER_WANTED_LEVEL, Player(), 4, 0); N(N_SET_PLAYER_WANTED_LEVEL_NOW, Player(), 0); };
            m.steps.push_back(out);
            m.steps.push_back(Escape("Lose the ~r~cops~s~."));
        }
        break;
    }
    // Hard: a third more enemies; Easy: a third fewer (not the hordes you must clear: the Elite Challenge counts them)
    if (g_heistDiff != 1) for (Step &st2 : m.steps) if (st2.enemies && (g_heistDiff == 2 || st2.type != S_KILL)) st2.enemies = std::max(1, st2.enemies * (g_heistDiff == 2 ? 4 : 2) / 3);
    m.coopPay = finale ? HeistTake(h) * g_heistCut[h] / 100 : 5000;   // a crew member's cut (the lobby's Crew Cut)
    if (finale) N(N_SET_PED_ARMOUR, Me(), 100);   // the crew comes dressed for it
    g_heistRun = h;
    EliteBegin(finale ? h : -1);
    m.onSuccess = [h, finale] { HeistStageDone(h, finale); g_heistRun = -1; };
    m.onFail = [] { g_heistRun = -1; };
    { bool test = g_heistTest; m.restart = [h, test] { g_heistTest = test; g_heistRetry = true; StartHeist(h); g_heistRetry = false; g_heistTest = false; }; }
    StartMission(m);
}

// ---------------------------------------------------------------- Isla Neón life: traffic, people, flights, activities
static const int NRING = (int)(sizeof ISLAND_RING / sizeof *ISLAND_RING);
#include "IslandLife.inc"

static std::string FormatTime(int ms) { char b[32]; std::snprintf(b, sizeof b, "%d:%02d.%02d", ms / 60000, ms / 1000 % 60, ms / 10 % 100); return b; }
static int g_trialStart = 0;
static void StartTimeTrial() {
    if (!InAnyVehicle()) { Notify("~r~Get in a vehicle first."); return; }
    Mission m; m.name = "ISLA NEON TIME TRIAL";
    Step s0 = Goto("Go to the ~y~start line~s~ on the Coast Road.", V3(ISLAND_RING[0][0], ISLAND_RING[0][1], ISLAND_RING[0][2]), 14.f);
    s0.onDone = [] { g_trialStart = Now(); Shard("~y~GO!", "Drive around the whole island"); Sound("CHECKPOINT_PERFECT", "HUD_MINI_GAME_SOUNDSET"); };
    m.steps.push_back(s0);
    for (int i = 1; i <= NRING; ++i) {
        const float *p = ISLAND_RING[i % NRING];
        Step s = Goto("Time trial: checkpoint ~y~" + std::to_string(i) + "/" + std::to_string(NRING) + "~s~.", V3(p[0], p[1], p[2]), 14.f);
        s.onDone = [] { Sound("CHECKPOINT_NORMAL", "HUD_MINI_GAME_SOUNDSET"); };
        m.steps.push_back(s);
    }
    m.timeLimitMs = 15 * 60000;
    m.onSuccess = [] {
        int t = Now() - g_trialStart;
        bool record = !g_bestTrial || t < g_bestTrial;
        int pay = 5000 + (record ? 10000 : 0);
        if (record) g_bestTrial = t;
        AddCash(pay); GiveRP(record ? 1500 : 500, "time trial");
        Shard(record ? "~g~NEW RECORD" : "~y~TIME TRIAL COMPLETE", FormatTime(t) + "   " + Money(pay));
        Save();
    };
    StartMission(m);
}
static void StartSkydive() {
    PayWhat what("skydive (job activity)");
    if (!Pay(500)) return;
    int me = Me();
    Mission m; m.name = "VOLCANO SKYDIVE";
    Step s = Goto("Open your parachute and land on the ~y~lookout~s~.", V3(ISLAND_LOOKOUT[0], ISLAND_LOOKOUT[1], ISLAND_LOOKOUT[2]), 30.f);
    s.onStart = [me] {
        if (InAnyVehicle()) { N(N_CLEAR_PED_TASKS_IMMEDIATELY, me); Wait(100); }
        N(N_GIVE_WEAPON_TO_PED, me, Joaat("gadget_parachute"), 1, 0, 1);
        N(N_DO_SCREEN_FADE_OUT, 400); Wait(450);
        N(N_SET_ENTITY_COORDS, me, ISLAND_VOLCANO[0] - 250.f, ISLAND_VOLCANO[1] - 250.f, 1200.f, 0, 0, 0, 0);
        Wait(300); N(N_DO_SCREEN_FADE_IN, 500);
    };
    m.steps.push_back(s);
    m.timeLimitMs = 4 * 60000;
    m.onSuccess = [] { AddCash(3000); GiveRP(800, "skydive"); Shard("~g~PERFECT LANDING", Money(3000)); };
    StartMission(m);
}
static void RentJetSki() {
    PayWhat what("jet ski rental (style)");
    if (!Pay(250)) return;
    uint32_t m = Joaat("seashark");
    if (!LoadModel(m)) return;
    int v = N<int>(N_CREATE_VEHICLE, m, ISLAND_PIEREND[0] + 8.f, ISLAND_PIEREND[1] - 6.f, 0.5f, ISLAND_PIEREND[3], 0, 0, 0);
    N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m);
    if (!v) return;
    N(N_SET_VEHICLE_COLOURS, v, 135, 135);
    ForgetEntity(v);
    N(N_SET_NEW_WAYPOINT, ISLAND_PIEREND[0], ISLAND_PIEREND[1]);
    Notify("Your ~b~jet ski~s~ is waiting at the end of the pier.");
}
static void StartParty() {
    for (int &p : g_partyPeds) DeleteEntity(p);
    g_partyPeds.clear();
    Vec3 c = V3(ISLAND_PLAZA[0], ISLAND_PLAZA[1], ISLAND_PLAZA[2]);
    SpawnPartyPed("WORLD_HUMAN_MUSICIAN", c);
    for (int i = 0; i < 14; ++i) {
        float a = i * 0.45f, r = 4.f + (i % 3) * 2.f;
        SpawnPartyPed(i % 4 == 0 ? "WORLD_HUMAN_DRINKING" : i % 4 == 1 ? "WORLD_HUMAN_CHEERING" : "WORLD_HUMAN_PARTYING", V3(c.x + std::cos(a) * r, c.y + std::sin(a) * r, c.z));
    }
    g_partyEnds = Now() + 10 * 60000;
    N(N_SET_NEW_WAYPOINT, c.x, c.y);
    Notify("The ~p~beach party~s~ has started at the central plaza of Isla Neon!");
}

// ---------------------------------------------------------------- Interaction menu
struct Item { std::string label, right, desc; std::function<void()> act; std::function<void()> hover = nullptr;   // hover: runs when the row gets selected (shop previews)
              std::function<void(int)> cycle = nullptr; };                                                            // left / right on a "< value >" row
enum MenuId { M_MAIN, M_INV, M_VEH, M_SELL, M_SITES, M_SITE, M_SITECLASS, M_REALESTATE, M_PTYPE, M_MYPROPS, M_PROP, M_BIZ, M_BIZONE,
              M_HEISTS, M_ISLAND, M_SERVICES, M_OPTIONS, M_JOBS, M_QUICK, M_BLIPS, M_HIDEJOBS, M_STYLE, M_ACTIVITIES, M_PROPHUB };
struct Frame { MenuId id; int param; int sel; };
static std::vector<Frame> g_stack;
static volatile bool g_wantMenu = false;

static long long g_hoverKey = -1;                              // which row's hover ran last
static std::function<bool(const Frame &)> g_menuBackHook;      // true: the back press was handled (shops revert previews, leave)
static bool g_menuTurn = false;                                 // the character on show can be turned around (Boutiques.inc)
static void BoutiquePalette(float left, float y, float w);
static const char *g_menuBanner = nullptr;                     // a ShopUI_Title_* texture dictionary drawn as the header
static void Open(MenuId id, int param = 0) { g_stack.push_back({id, param, 0}); g_hoverKey = -1; Sound("SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET"); }
static void CloseMenu() { g_menuOpen = false; g_stack.clear(); g_hoverKey = -1; }

static void BuyCar(const CatCar *c) {
    PayWhat what("vehicle");
    if (c->model == "kosatka") {
        int i = FindProp("Kosatka");
        if (Owns("Kosatka")) { Notify("You already own the Kosatka."); return; }
        BuyProperty(i);
        return;
    }
    std::string where = AirOrSea(c->cls) ? (c->cls == 14 ? "@sea" : "@air") : FreeGarage();
    if (where == "!") { Notify("~r~Your garages are full~s~ (" + std::to_string(GarageCapacity()) + "). Buy a property or sell a vehicle."); return; }
    if (!Pay(c->price)) return;
    GVeh g; g.prop = where; g.model = c->model; g.plate = "GORI";
    g_garage.push_back(g);
    Save();
    GiveRP(100, "new vehicle");
    Notify("~g~" + c->name + "~s~ delivered to: ~b~" + GarageLabel(where) + "~s~.");
}

static std::string BizStatus(int pi) {
    BizState *b = BizOf(PROPS[pi].name);
    if (!b) return "";
    int type = PROPS[pi].type;
    char buf[64];
    if (ProductionOf(type)) { std::snprintf(buf, sizeof buf, "Stock %d%% | Sup %d%%", (int)b->stock, (int)b->supplies); return buf; }
    if (IsCargo(type)) { std::snprintf(buf, sizeof buf, "%d/%d", (int)b->stock, CargoMaxP(pi)); return buf; }
    int perDay, cap; SafeIncome(type, perDay, cap);
    if (perDay) return "Safe " + Money(b->safe);
    return "";
}

#include "Casino.inc"
#include "Internet.inc"
static float DcSpeed(int pi) {   // production speed: equipment +60%, staff +40%
    float k = 1.f;
    for (const CustCat &c : CUSTOM) if (CatFor(pi, c)) {
        if (!std::strcmp(c.name, "Equipment") && CustChoice(pi, c) > 0) k += 0.6f;
        if (!std::strcmp(c.name, "Staff") && CustChoice(pi, c) > 0) k += 0.4f;
    }
    return k;
}
static int g_secSeat = 0;   // 0 standing, 1 sitting down, 2 computer open
// ---------------------------------------------------------------- the Mile High Club plaza: a finished block, not a building site
// The construction site's scenario points (builders drilling, hammering, welding) are blocked over the whole block and its
// ped paths are switched on; while you are near, the plaza has its own life: people on the benches, strolling, on the
// phone, having a coffee. They are ordinary ambient peds (released when you leave, the game cleans them up).
static int g_plazaBlock = 0;
static std::vector<int> g_plazaPeds;
static void PlazaTick() {
    static int next = 0;
    if (Now() < next) return;
    next = Now() + 1500;
    Vec3 mp = Pos(Me()), c = V3(PLAZA_CENTER[0], PLAZA_CENTER[1], PLAZA_CENTER[2]);
    float d = std::hypot(mp.x - c.x, mp.y - c.y);
    if (d < 400.f && !g_plazaBlock) {
        g_plazaBlock = N<int>(N_ADD_SCENARIO_BLOCKING_AREA, PLAZA_BOX[0], PLAZA_BOX[1], PLAZA_BOX[2], PLAZA_BOX[3], PLAZA_BOX[4], PLAZA_BOX[5], 0, 1, 1, 1) + 1;
        N(N_SET_PED_PATHS_IN_AREA, PLAZA_BOX[0], PLAZA_BOX[1], PLAZA_BOX[2], PLAZA_BOX[3], PLAZA_BOX[4], PLAZA_BOX[5], 1, 0);
        // builders already standing there go away
        int peds[2 + 60 * 2] = {0}; peds[0] = 60;   // script array: size, then 8-byte slots
        int n = N<int>(N_GET_PED_NEARBY_PEDS, Me(), peds, -1);
        for (int k = 0; k < n && k < 60; ++k) {
            int pd = peds[2 + k * 2];
            if (!Exists(pd) || N<int>(N_IS_PED_A_PLAYER, pd) || N<int>(N_IS_PED_IN_ANY_VEHICLE, pd, 0)) continue;
            Vec3 q = Pos(pd);
            if (q.x < PLAZA_BOX[0] || q.x > PLAZA_BOX[3] || q.y < PLAZA_BOX[1] || q.y > PLAZA_BOX[4]) continue;
            if (NB(N<int>(N_IS_PED_USING_ANY_SCENARIO, pd))) { N(N_SET_ENTITY_AS_MISSION_ENTITY, pd, 1, 1); N(N_DELETE_PED, &pd); }
        }
        Log("plaza: scenario blocking on, ped paths on");
    }
    for (size_t k = 0; k < g_plazaPeds.size();) {
        int pd = g_plazaPeds[k];
        if (!Exists(pd) || N<int>(N_IS_ENTITY_DEAD, pd, 0)) { g_plazaPeds.erase(g_plazaPeds.begin() + k); continue; }
        ++k;
    }
    if (d > 220.f || g_inside >= 0 || g_mActive) {   // away (or busy): let the game keep or remove them
        for (int pd : g_plazaPeds) { int q = pd; N(N_SET_PED_AS_NO_LONGER_NEEDED, &q); }
        g_plazaPeds.clear();
        return;
    }
    static const char *MODELS[] = {"a_m_y_business_01", "a_f_y_business_01", "a_m_y_business_02", "a_f_y_business_02", "a_m_m_business_01", "a_f_y_business_04",
                                   "a_m_y_hipster_01", "a_f_y_hipster_02", "a_m_y_downtown_01", "a_f_y_tourist_01", "a_m_y_bevhills_01", "a_f_y_bevhills_02"};
    static const char *IDLE[] = {"WORLD_HUMAN_STAND_MOBILE", "WORLD_HUMAN_AA_COFFEE", "WORLD_HUMAN_SMOKING", "WORLD_HUMAN_TOURIST_MAP", "WORLD_HUMAN_HANG_OUT_STREET", "WORLD_HUMAN_STAND_IMPATIENT"};
    const int NB_ = (int)(sizeof PLAZA_BENCHES / sizeof *PLAZA_BENCHES), NS = (int)(sizeof PLAZA_SPOTS / sizeof *PLAZA_SPOTS);
    if ((int)g_plazaPeds.size() >= 14) return;
    // one new person per tick, somewhere you are not looking straight at from close by
    uint32_t m = Joaat(MODELS[Rand((int)(sizeof MODELS / sizeof *MODELS))]);
    if (!LoadModel(m)) return;
    int kind = Rand(10);
    float x, y, z, h;
    if (kind < 4) { int b = Rand(NB_); x = PLAZA_BENCHES[b][0]; y = PLAZA_BENCHES[b][1]; z = PLAZA_BENCHES[b][2]; h = PLAZA_BENCHES[b][3]; }
    else { int sp = Rand(NS); x = PLAZA_SPOTS[sp][0] + (float)(Rand(60) - 30) / 10.f; y = PLAZA_SPOTS[sp][1] + (float)(Rand(60) - 30) / 10.f; z = PLAZA_SPOTS[sp][2]; h = (float)Rand(360); }
    if (std::hypot(mp.x - x, mp.y - y) < 12.f) { N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m); return; }
    for (int pd : g_plazaPeds) { Vec3 q = Pos(pd); if (kind < 4 && std::hypot(q.x - x, q.y - y) < 0.8f) { N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m); return; } }
    int ped = N<int>(N_CREATE_PED, 4, m, x, y, z + 0.5f, h, 0, 0);
    N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m);
    if (!ped) return;
    N(N_SET_PED_RANDOM_COMPONENT_VARIATION, ped, 0);
    if (kind < 4 && SeatPed(ped, x, y, z + 0.4f, 0.7f)) {} else if (kind < 4) N(N_TASK_START_SCENARIO_AT_POSITION, ped, "PROP_HUMAN_SEAT_BENCH", x, y, z + 0.5f, h, 0, 1, 1);
    else if (kind < 7) N(N_TASK_WANDER_IN_AREA, ped, PLAZA_CENTER[0], PLAZA_CENTER[1], PLAZA_CENTER[2], 90.f, 4.f, 6.f);
    else N(N_TASK_START_SCENARIO_IN_PLACE, ped, IDLE[Rand((int)(sizeof IDLE / sizeof *IDLE))], 0, 1);
    g_plazaPeds.push_back(ped);
}
#include "Gardens.inc"   // Hawick Gardens' residents
// buy the data center at its door, like walking into a Maze Bank listing
static void DcDoorTick() {
    static int pi = -2;
    if (pi == -2) pi = FindProp("Mile High Data Center");
    if (pi < 0 || Owns(PROPS[pi].name) || g_inside >= 0 || g_menuOpen || InAnyVehicle()) return;
    Vec3 e = V3(DC_ENTRANCE[0], DC_ENTRANCE[1], DC_ENTRANCE[2]), mp = Pos(Me());
    float d = Dist(mp, e);
    if (d < 30.f) Marker(e, 0, 170, 255);
    if (d > 1.6f) return;
    Help("~b~Mile High Data Center~s~~n~A server farm for hire under the Mile High Club.~n~Press ~INPUT_CONTEXT~ to buy it for ~g~" + Money(PROPS[pi].price) + "~s~.");
    if (JustPressed(51)) BuyProperty(pi);
}
static int g_secSince = 0;
static bool DeskTick(int pi, const float *at, const char *what, void (*open)(int), const Vec3 &mp, bool onFoot);
static void BizOpenSecuroServ(int pi); static void BizOpenDataNet(int pi); static bool BizAppOpen();   // BizAppsUI.inc: Rockstar's own apps
static bool SecuroServTick(int pi, const Vec3 &mp, bool onFoot) { return DeskTick(pi, MHC_COMPUTER, "the SecuroServ computer", BizOpenSecuroServ, mp, onFoot); }
static bool DataTerminalTick(int pi, const Vec3 &mp, bool onFoot) { return DeskTick(pi, DC_TERMINAL, "the DataNet terminal", BizOpenDataNet, mp, onFoot); }
// sit at a desk (GTA Online's office computer), open its site; logging off stands you up
static bool DeskTick(int pi, const float *at, const char *what, void (*open)(int), const Vec3 &mp, bool onFoot) {
    int me = Me();
    Vec3 pc = V3(at[0], at[1], at[2]);
    if (g_secSeat == 1 && Now() > g_secSince + 2600) { g_secSeat = 2; open(pi); }
    if (g_secSeat == 2 && !g_webOpen && !BizAppOpen()) {   // logged off: stand up, then run what was chosen (a mission, the garage)
        g_secSeat = 0; N(N_CLEAR_PED_TASKS, me);
        if (g_secPending) { auto f = g_secPending; g_secPending = nullptr; Wait(600); f(); }
        return true;
    }
    if (g_secSeat) return true;
    if (!onFoot || g_menuOpen || std::hypot(mp.x - pc.x, mp.y - pc.y) > 1.4f || std::fabs(mp.z - pc.z) > 2.5f) return false;   // pc is on the floor
    Help(std::string("Press ~INPUT_CONTEXT~ to use ") + what + ".");
    if (JustPressed(51)) {
        // GTA Online's office desk: sit in the chair facing the monitors
        if (!SeatPed(me, pc.x, pc.y, pc.z + 0.5f, 0.9f)) N(N_TASK_START_SCENARIO_AT_POSITION, me, "PROP_HUMAN_SEAT_COMPUTER", pc.x, pc.y, pc.z + 0.5f, at[3], 0, 1, 1);
        g_secSeat = 1; g_secSince = Now();
    }
    return true;
}
#include "SpecialVehicles.inc"
#include "Yacht.inc"
static void NaptFeedDynasty8(std::vector<int> &slots);
#include "Web.inc"
#include "NewApartmentsRt.inc"   // the new apartments' doors and Dynasty 8 rows
#include "BizApps.inc"
#include "BizAppsUI.inc"
#include "DarnellInc.inc"
#include "Phone.inc"
static int g_ibtn = 0;
static void TextLong(const std::string &t, float x, float y, float scale, int r, int g, int b, float wrapL, float wrapR) {   // over 99 characters: several components
    N(N_SET_TEXT_FONT, 0); N(N_SET_TEXT_SCALE, scale, scale); N(N_SET_TEXT_COLOUR, r, g, b, 255); N(N_SET_TEXT_WRAP, wrapL, wrapR);
    N(N_BEGIN_TEXT_COMMAND_DISPLAY_TEXT, t.size() > 90 ? "CELL_EMAIL_BCON" : "STRING");   // CELL_EMAIL_BCON: ~a~ repeated, for text over 99 characters
    for (size_t i = 0; i < t.size(); i += 90) N(N_ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME, t.substr(i, 90).c_str());
    N(N_END_TEXT_COMMAND_DISPLAY_TEXT, x, y, 0);
}
static int TextLines(const std::string &t, float x, float y, float scale, float wrapL, float wrapR) {
    N(N_SET_TEXT_FONT, 0); N(N_SET_TEXT_SCALE, scale, scale); N(N_SET_TEXT_WRAP, wrapL, wrapR);
    N(N_BEGIN_TEXT_COMMAND_GET_NUMBER_OF_LINES_FOR_STRING, t.size() > 90 ? "CELL_EMAIL_BCON" : "STRING");
    for (size_t i = 0; i < t.size(); i += 90) N(N_ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME, t.substr(i, 90).c_str());
    return std::max(1, N<int>(N_END_TEXT_COMMAND_GET_NUMBER_OF_LINES_FOR_STRING, x, y));
}
// the game's instructional buttons, bottom right: control and what it does, the first one the rightmost
static void Buttons(const std::vector<std::pair<int, std::string>> &btns) {
    if (!g_ibtn) g_ibtn = N<int>(N_REQUEST_SCALEFORM_MOVIE, "instructional_buttons");
    if (!NB(N<int>(N_HAS_SCALEFORM_MOVIE_LOADED, g_ibtn))) return;
    static int builtAt = 0;
    static std::string shown;
    std::string key;
    for (auto &b : btns) key += std::to_string(b.first) + b.second;
    if (key != shown || Now() - builtAt > 1000) {
        builtAt = Now(); shown = key;
        N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, g_ibtn, "CLEAR_ALL"); N(N_END_SCALEFORM_MOVIE_METHOD);
        for (int i = 0; i < (int)btns.size(); ++i) {
            N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, g_ibtn, "SET_DATA_SLOT");
            N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, i);
            N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_PLAYER_NAME_STRING, N<const char *>(N_GET_CONTROL_INSTRUCTIONAL_BUTTONS_STRING, 2, btns[i].first, 1));
            N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_PLAYER_NAME_STRING, btns[i].second.c_str());
            N(N_END_SCALEFORM_MOVIE_METHOD);
        }
        N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, g_ibtn, "DRAW_INSTRUCTIONAL_BUTTONS"); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, 0); N(N_END_SCALEFORM_MOVIE_METHOD);
    }
    N(N_DRAW_SCALEFORM_MOVIE_FULLSCREEN, g_ibtn, 255, 255, 255, 255, 0);
}
static void MenuButtons() { Buttons({{202, "Back"}, {201, "Select"}}); }
// the activities' lobbies (Coronas.inc, after every activity)
static bool CoronaActive();
static void OpenRaceCorona(int idx);
static void OpenSvCorona(int loc);
static void OpenDmCorona(int arena);
static void OpenAwCorona();
static void OpenHeistCorona(int h);
// the next job vote (NextJob.inc, after the lobbies)
static bool NjActive();
static void NextJobContact(const std::string &missionName, bool shared, bool host);
static void NextJobRace(const std::string &file, const std::string &type, bool shared, bool host);
static void NextJobSurvival(int loc, bool shared, bool host);
static void NextJobDeathmatch(int arena, bool host);
static void NextJobArena(int mode, bool shared, bool host);
#include "Shops.inc"
#include "ModShop.inc"
#include "JobBoard.inc"   // a job's results board
#include "Races.inc"
#include "AcidLab.inc"
#include "JobMaps.inc"   // the places of deathmatches and survivals, the players' own too
#include "Deathmatch.inc"
#include "CoronaFE.inc"   // the game's own lobby menu
#include "JobPhoto.inc"   // the photo on a job's card
#include "Corona.inc"
#include "ContactMissions.inc"
#include "Survival.inc"
#include "ArenaWar.inc"
#include "Coronas.inc"
#include "NextJob.inc"   // GTA Online's vote on the next job (mp_next_job_selection) after a job's results

// ---- Interaction Menu helpers (Online's options)
// Quick GPS destinations: the nearest of each kind
struct QgpsKind { const char *name; std::vector<std::pair<float, float>> at; };
static const QgpsKind QGPS[] = {
    {"None", {}},
    {"Ammu-Nation", {{1692.f, 3758.f}, {252.f, -50.f}, {842.f, -1033.f}, {-330.f, 6083.f}, {-662.f, -935.f}, {-1305.f, -394.f}, {-1118.f, 2697.f},
                     {2567.f, 294.f}, {-3171.f, 1087.f}, {22.f, -1107.f}, {810.f, -2157.f}}},
    {"Barber", {{-814.f, -183.f}, {136.f, -1708.f}, {-1282.f, -1117.f}, {1931.f, 3730.f}, {1212.f, -472.f}, {-32.f, -152.f}, {-278.f, 6228.f}}},
    {"Clothes Store", {{72.f, -1399.f}, {-822.f, -1073.f}, {426.f, -806.f}, {-1193.f, -768.f}, {1696.f, 4829.f}, {4.f, 6512.f}, {1190.f, 2713.f},
                       {-3172.f, 1048.f}, {-1108.f, 2709.f}, {614.f, 2762.f}, {125.f, -223.f}, {-708.f, -152.f}, {-163.f, -302.f}, {-1450.f, -237.f}}},
    {"Tattoo Parlor", {{1322.f, -1651.f}, {-1153.f, -1425.f}, {322.f, 180.f}, {-3170.f, 1075.f}, {1864.f, 3747.f}, {-293.f, 6200.f}}},
    {"Los Santos Customs", {{-365.4f, -131.8f}, {731.8f, -1088.9f}, {-1155.5f, -2005.4f}, {1175.f, 2640.f}, {110.9f, 6626.4f}}},
    {"Benny's Original Motor Works", {{-205.f, -1305.f}}},
    {"Convenience Store", {{25.f, -1347.f}, {-48.f, -1757.f}, {1136.f, -982.f}, {1163.f, -323.f}, {374.f, 326.f}, {2557.f, 382.f}, {-3041.f, 585.f},
                           {-3243.f, 1001.f}, {547.f, 2671.f}, {1961.f, 3741.f}, {1729.f, 6414.f}, {1698.f, 4924.f}, {-707.f, -914.f}, {-1222.f, -907.f},
                           {-1487.f, -379.f}, {-2968.f, 391.f}, {1166.f, 2708.f}, {2678.f, 3281.f}}},
    {"Arena War", {{-376.f, -1862.f}}},
    {"Your Property", {}},
};
static const int NQGPS = (int)(sizeof QGPS / sizeof *QGPS);
static int g_qgps = 0;
static void QuickGps() {
    if (g_qgps == 0) { N(N_SET_WAYPOINT_OFF); Notify("Waypoint removed."); return; }
    Vec3 me = Pos(Me());
    float bx = 0, by = 0, bd = 1e12f;
    if (QGPS[g_qgps].at.empty()) {   // your properties
        for (int i = 0; i < NPROPS; ++i) if (Owns(PROPS[i].name)) { float d = Dist2(me, V3(PROPS[i].x, PROPS[i].y, 0)); if (d < bd) { bd = d; bx = PROPS[i].x; by = PROPS[i].y; } }
        if (bd > 1e11f) { Notify("You don't own a property yet."); return; }
    } else for (auto &p : QGPS[g_qgps].at) { float d = Dist2(me, V3(p.first, p.second, 0)); if (d < bd) { bd = d; bx = p.first; by = p.second; } }
    N(N_SET_NEW_WAYPOINT, bx, by);
    Sound("WAYPOINT_SET", "HUD_FRONTEND_DEFAULT_SOUNDSET");
}
// the other players in our session, for Highlight Player
static int g_hlSel = 0;
static std::vector<std::pair<unsigned, std::string>> PlayersHere() {
    std::vector<std::pair<unsigned, std::string>> out;
    if (!LO().getPlayers || !YouActive()) return out;
    std::vector<char> buf(8192);
    LO().getPlayers(buf.data(), (int)buf.size());
    std::string line;
    for (const char *c = buf.data(); ; ++c) {
        if (*c == '\n' || !*c) {
            auto f = Split(line, '|');
            if (f.size() >= 6 && f[5] == "1") out.push_back({(unsigned)std::strtoul(f[0].c_str(), nullptr, 10), f[1]});
            line.clear();
            if (!*c) break;
        } else line += *c;
    }
    return out;
}
// Passive Mode: the server refuses damage to and from a passive player; we keep the weapons down
static bool g_passive = false;
static int g_passiveAt = 0;
static bool InActivity() {
    return CreatorOn() || (g_mActive && !g_m.freemode) || (g_race.phase != RP_NONE && g_race.phase != RP_LOBBY) || (g_aw.phase != AWP_NONE && g_aw.phase != AWP_LOBBY) ||
           (g_sv.phase != SVP_NONE && g_sv.phase != SVP_LOBBY) || (g_dm.phase != DP_NONE && g_dm.phase != DP_LOBBY);
}
#include "JobSession.inc"   // a job is played in its own session: no freemode on the map, Online's transition in and out
#include "JobCreator.inc"   // GTA Online's Creator: the players' own races, deathmatches and survivals
#include "PauseOnline.inc"   // the ONLINE tab of the pause menu
#include "WorldJobs.inc"   // the jobs on the map: blip, corona, card
#include "JobPhotos.inc"   // the photographer of the job cards (by command)
static void TogglePassive() {
    if (!g_passive && InActivity()) { Notify("~r~Passive Mode is not available during a job."); return; }
    if (Now() - g_passiveAt < 5000) { Notify("Wait a moment before changing Passive Mode again."); return; }
    g_passive = !g_passive; g_passiveAt = Now();
    if (g_passive) N(N_SET_CURRENT_PED_WEAPON, Me(), Joaat("WEAPON_UNARMED"), 1);
    Notify(g_passive ? "Passive Mode ~g~enabled~s~." : "Passive Mode ~r~disabled~s~.");
}
static void PassiveTick() {
    if (g_passive && (!YouActive() || InActivity())) { g_passive = false; Notify("Passive Mode ~r~disabled~s~."); }
    if (!g_passive) return;
    for (int c : {24, 25, 37, 45, 47, 58, 140, 141, 142, 143, 257, 263, 264, 68, 69, 70, 91, 92}) N(N_DISABLE_CONTROL_ACTION, 0, c, 1);
    N(N_DISABLE_PLAYER_FIRING, Player(), 1);
}
// Simeon's showroom (Premium Deluxe Motorsport) is locked in story mode outside its missions: open, like Online's
static void DoorsTick() {
    static int at = 0;
    if (!YouActive() || Now() - at < 2000) return;
    at = Now();
    if (Dist(Pos(Me()), V3(-45.f, -1100.f, 26.f)) > 150.f) return;
    static const struct { const char *model; float x, y, z; } doors[] = {
        {"v_ilev_csr_door_l", -37.33f, -1108.87f, 26.72f}, {"v_ilev_csr_door_r", -39.13f, -1108.21f, 26.72f},
        {"v_ilev_csr_door_l", -60.55f, -1094.75f, 26.89f}, {"v_ilev_csr_door_r", -59.89f, -1092.95f, 26.88f}};
    for (auto &d : doors) N(N_SET_STATE_OF_CLOSEST_DOOR_OF_TYPE, Joaat(d.model), d.x, d.y, d.z, 0, 0.f, 0);
}
// rank, passive and "in an activity" (a private session) to LocalOnline, once a second
static void PlayerInfoTick() {
    static int at = 0;
    if (!LO().setPlayerInfo || Now() - at < 1000) return;
    at = Now();
    LO().setPlayerInfo(LevelOf(g_rp), (g_passive ? 1 : 0) | (InActivity() ? 2 : 0));
}
// Appearance: walk style, mood, accessories
struct NamedSet { const char *name, *set; };
static const NamedSet WALKS[] = {{"Normal", ""}, {"Gangster", "move_m@gangster@generic"}, {"Confident", "move_m@confident"}, {"Tough", "move_m@tough_guy@"},
                                 {"Posh", "move_m@posh@"}, {"Sassy", "move_f@sassy"}, {"Hurried", "move_m@hurry@a"}, {"Swagger", "move_m@swagger"},
                                 {"Drunk", "move_m@drunk@moderatedrunk"}, {"Injured", "move_m@injured"}};
static const int NWALKS = (int)(sizeof WALKS / sizeof *WALKS);
static const NamedSet MOODS[] = {{"Normal", ""}, {"Happy", "mood_happy_1"}, {"Angry", "mood_angry_1"}, {"Injured", "mood_injured_1"}, {"Stressed", "mood_stressed_1"},
                                 {"Smug", "mood_smug_1"}, {"Sulk", "mood_sulk_1"}, {"Aiming", "mood_aiming_1"}, {"Sleeping", "mood_sleeping_1"}};
static const int NMOODS = (int)(sizeof MOODS / sizeof *MOODS);
static int g_walk = 0, g_mood = 0;
static void ApplyWalk() {
    int me = Me();
    if (!*WALKS[g_walk].set) { N(N_RESET_PED_MOVEMENT_CLIPSET, me, 0.25f); return; }
    N(N_REQUEST_CLIP_SET, WALKS[g_walk].set);
    for (int i = 0; i < 40 && !NB(N<int>(N_HAS_CLIP_SET_LOADED, WALKS[g_walk].set)); ++i) Wait(25);
    N(N_SET_PED_MOVEMENT_CLIPSET, me, WALKS[g_walk].set, 0.25f);
}
static void ApplyMood() {
    if (!*MOODS[g_mood].set) N(N_CLEAR_FACIAL_IDLE_ANIM_OVERRIDE, Me());
    else N(N_SET_FACIAL_IDLE_ANIM_OVERRIDE, Me(), MOODS[g_mood].set, 0);
}
static int g_accSaved[3][2] = {{-1, 0}, {-1, 0}, {-1, 0}};   // hat (prop 0), glasses (prop 1), mask (component 1): what was taken off
static bool AccessoryOn(int k) {
    int me = Me();
    if (k == 2) return N<int>(N_GET_PED_DRAWABLE_VARIATION, me, 1) > 0;
    return N<int>(N_GET_PED_PROP_INDEX, me, k, 0) >= 0;
}
static void ToggleAccessory(int k) {
    int me = Me();
    if (AccessoryOn(k)) {   // off, remembering it
        if (k == 2) { g_accSaved[2][0] = N<int>(N_GET_PED_DRAWABLE_VARIATION, me, 1); g_accSaved[2][1] = N<int>(N_GET_PED_TEXTURE_VARIATION, me, 1); N(N_SET_PED_COMPONENT_VARIATION, me, 1, 0, 0, 0); }
        else { g_accSaved[k][0] = N<int>(N_GET_PED_PROP_INDEX, me, k, 0); g_accSaved[k][1] = N<int>(N_GET_PED_PROP_TEXTURE_INDEX, me, k); N(N_CLEAR_PED_PROP, me, k, 0); }
        return;
    }
    if (g_accSaved[k][0] < 0) { Notify("Nothing to put back on: change your outfit in a clothes store."); return; }
    if (k == 2) N(N_SET_PED_COMPONENT_VARIATION, me, 1, g_accSaved[2][0], g_accSaved[2][1], 0);
    else N(N_SET_PED_PROP_INDEX, me, k, g_accSaved[k][0], g_accSaved[k][1], 1, 0);
}

static void HbOpen();
static void HbFrame();
static bool HbUsing();
#include "AptActs.inc"   // GTA Online's apartment activities in our own interiors
#include "Activities.inc"   // chairs, beds, juice, billiards, computers... everywhere (acts_data.h)
#include "Interaction.inc"   // the interaction menu's own pages
#include "Boutiques.inc"   // clothes stores, barbers, tattoo parlours, masks, convenience stores
#include "CasinoTables.inc"   // the casino's games at their tables and machines
#include "HeistBoard.inc"   // GTA Online's heist planning board (HEIST_MP) on the apartment wall
#include "Impromptu.inc"   // Impromptu Race against a player nearby
#include "Org.inc"   // SecuroServ and the Motorcycle Clubs
#include "Buzzer.inc"   // GTA Online's apartment buzzer: ring another player's home, the owner lets you in

// any activity under way, and leaving it from the interaction menu (the host's leaving closes it for everyone)
static bool CanQuitActivity() {
    return g_mActive || (g_race.phase != RP_NONE && g_race.phase != RP_LOBBY && g_race.phase != RP_RESULTS) || (g_dm.phase != DP_NONE && g_dm.phase != DP_LOBBY && g_dm.phase != DP_RESULTS) ||
           (g_sv.phase != SVP_NONE && g_sv.phase != SVP_LOBBY) || (g_aw.phase != AWP_NONE && g_aw.phase != AWP_LOBBY && g_aw.phase != AWP_RESULTS);
}
static void QuitActivity() {
    if (g_mActive) { FailMission("You quit the job."); return; }
    auto leave = [](bool host) {
        if (host) { if (LO().jobUpdate) LO().jobUpdate(COOP_CLOSED, 0, 0, 0, 0, ""); }
        else if (LO().jobJoin) LO().jobJoin(0);
    };
    if (g_race.phase != RP_NONE) { if (g_race.online) leave(g_race.host); RaceCleanup(); }
    else if (g_dm.phase != DP_NONE) { leave(g_dm.host); DmCleanup(); }
    else if (g_sv.phase != SVP_NONE) { if (g_sv.host) SvHostEnd(); else if (!g_sv.solo) leave(false); SvFinish(); }   // the waves survived are paid
    else if (g_aw.phase != AWP_NONE) { if (!g_aw.solo) leave(g_aw.host); AwCleanup(); }
}

static void BuildMenu(const Frame &f, std::string &title, std::string &sub, std::vector<Item> &items) {
    items.clear();
    switch (f.id) {
    case M_MAIN: {
        title = "Interaction Menu"; sub = "INTERACTION MENU";
        const bool job = InActivity();   // in a job Online leaves out what belongs to freemode
        if (CanQuitActivity()) {   // asked twice, like Online's "Are you sure you want to quit?"
            static int asked = 0;
            bool sure = Now() - asked < 5000;
            items.push_back({"Quit Job", sure ? "Confirm" : "", sure ? "Are you sure you want to quit?" : "Leave this job and go back to the session.", [sure] {
                if (!sure) { asked = Now(); return; }
                asked = 0; CloseMenu(); QuitActivity();
            }});
        }
        {   // Quick GPS: left / right through the destinations, select to set the waypoint (Online's PIM_TQGPS)
            items.push_back({"Quick GPS", "< " + std::string(QGPS[g_qgps].name) + " >", "Select to place your waypoint at a set location.",
                             [] { QuickGps(); }, nullptr, [](int d) { g_qgps = (g_qgps + d + NQGPS) % NQGPS; }});
        }
        if (g_inside >= 0 && TYPES[PROPS[g_inside].type].business) {
            int pi = g_inside;
            items.push_back({PROPS[pi].name, ">", "Manage this business.", [pi] { Open(M_BIZONE, pi); }});
        }
        if (!job) OrgMainRow(items);
        items.push_back({"Health and Ammo", ">", "Eat snacks, wear body armor and buy ammo.", [] { Open(M_INV); }});
        items.push_back({"Appearance", ">", "Walk style, mood and accessories.", [] { Open(M_STYLE); }});
        items.push_back({"Manage Vehicles", ">", "Request, return or sell your personal vehicles.", [] { Open(M_VEH); }});
        if (!job) items.push_back({"Services", ">", "Lester, Ammu-Nation, your special vehicles and the Acid Lab.", [] { Open(M_SERVICES); }});
        if (!job) {
            std::string busy = g_race.phase == RP_LOBBY || g_aw.phase == AWP_LOBBY || g_sv.phase == SVP_LOBBY || g_dm.phase == DP_LOBBY ? "Lobby" :
                               g_mActive || g_aw.phase != AWP_NONE || g_sv.phase != SVP_NONE ? "Playing" : "";
            items.push_back({"Activities", busy.empty() ? ">" : busy, "Contact missions, heists, races, Arena War, Survival, Deathmatch and the other players' jobs.", [] { Open(M_ACTIVITIES); }});
        }
        if (!job) items.push_back({"Properties", ">", "Your properties and businesses, Real Estate, the vehicle websites and the Internet.", [] { Open(M_PROPHUB); }});
        if (!PlayersHere().empty() && Freemode()) items.push_back({"Impromptu Race", ">", "Race a player nearby to a destination.", [] { Open((MenuId)1234); }});
        {   // Highlight Player: the chosen player's blip flashes (Online's PIM_TITLE12)
            auto ps = PlayersHere();
            if (!ps.empty()) {
                g_hlSel = (g_hlSel % (int)ps.size() + (int)ps.size()) % (int)ps.size();
                unsigned id = ps[g_hlSel].first;
                items.push_back({"Highlight Player", "< " + ps[g_hlSel].second + " >", "Highlight a player on the radar.",
                                 [id] { if (LO().highlightPlayer) LO().highlightPlayer(id, 10000); Notify("Player highlighted on the radar."); }, nullptr,
                                 [](int d) { g_hlSel += d; }});
            }
        }
        if (!job) {   // where you respawn (Online's PIM_TSPAWN)
            std::vector<std::string> homes = {""};
            for (auto &p : PROPS) if (Owns(p.name) && !TYPES[p.type].business) homes.push_back(p.name);
            int at = 0; for (int i = 0; i < (int)homes.size(); ++i) if (homes[i] == g_spawnProp) at = i;
            items.push_back({"Spawn Location", "< " + (at ? homes[at] : std::string("Last Location")) + " >", "Where you respawn in freemode.", nullptr, nullptr, [homes, at](int d) {
                g_spawnProp = homes[(at + d + (int)homes.size()) % (int)homes.size()]; Save(); RefreshPropertyBlips(); }});
        }
        items.push_back({"Map Blip Options", ">", "Choose which blips are shown on the map and radar.", [] { Open(M_BLIPS); }});
        items.push_back({"Preferences", ">", "Online map and other settings.", [] { Open(M_OPTIONS); }});
        if (!job) items.push_back({g_passive ? "Disable Passive Mode" : "Enable Passive Mode", "",
                         g_passive ? "Turn passive mode off: you can attack and be attacked by other players again." :
                                     "In passive mode other players can't hurt you, and you can't use weapons against them.",
                         [] { TogglePassive(); }});
        if (!job) items.push_back({"Kill Yourself", "", "Respawn at your home or the nearest hospital.", [] { CloseMenu(); N(N_SET_ENTITY_HEALTH, Me(), 0, 0, 0); }});
        break;
    }
    case M_STYLE: {
        title = "Appearance"; sub = "APPEARANCE";
        items.push_back({"Walk Style", "< " + std::string(WALKS[g_walk].name) + " >", "How your character walks.", [] { ApplyWalk(); },
                         nullptr, [](int d) { g_walk = (g_walk + d + NWALKS) % NWALKS; ApplyWalk(); }});
        items.push_back({"Mood", "< " + std::string(MOODS[g_mood].name) + " >", "Your character's expression.", [] { ApplyMood(); },
                         nullptr, [](int d) { g_mood = (g_mood + d + NMOODS) % NMOODS; ApplyMood(); }});
        items.push_back({"Hat", AccessoryOn(0) ? "On" : "Off", "Take your hat or helmet off, or put it back on.", [] { ToggleAccessory(0); }});
        items.push_back({"Glasses", AccessoryOn(1) ? "On" : "Off", "Take your glasses off, or put them back on.", [] { ToggleAccessory(1); }});
        items.push_back({"Mask", AccessoryOn(2) ? "On" : "Off", "Take your mask off, or put it back on.", [] { ToggleAccessory(2); }});
        break;
    }
    case M_ACTIVITIES: {
        title = "Activities"; sub = "ACTIVITIES";
        items.push_back({"Contact Missions", ">", "Your contacts' jobs, by rank: from Gerald and Simeon to Sessanta, Franklin and Oscar.", [] { Open((MenuId)CMM_LIST); }});
        items.push_back({"Heists", ">", "Preps and finales with Lester.", [] { Open(M_HEISTS); }});
        items.push_back({"Races", g_race.phase == RP_LOBBY ? "Lobby >" : ">", "Races: solo or with the other players, paid by position.", [] { Open((MenuId)RM_LIST); }});
        items.push_back({"Arena War", g_aw.phase == AWP_LOBBY ? "Lobby >" : g_aw.phase != AWP_NONE ? "Playing >" : ">", "Events in the Maze Bank Arena, alone against bots or online.", [] { Open((MenuId)AW_MENU); }});
        items.push_back({"Survival", g_sv.phase == SVP_LOBBY ? "Lobby >" : g_sv.phase != SVP_NONE ? "Playing >" : ">", "Ten waves of enemies, alone or with the other players.", [] { Open((MenuId)SV_LIST); }});
        if (CoopAvailable()) items.push_back({"Deathmatch", g_dm.phase == DP_LOBBY ? "Lobby >" : ">", "Fight the other players in an arena, paid by position.", [] { Open((MenuId)DM_LIST); }});
        if (CoopAvailable()) items.push_back({"Jobs", g_coopJobs.empty() ? ">" : std::to_string(g_coopJobs.size()) + " >", "Join another player's job and get paid when it passes.", [] { Open(M_JOBS); }});
        break;
    }
    case M_PROPHUB: {
        title = "Properties"; sub = "PROPERTIES";
        items.push_back({"My Properties", ">", "Fast travel, enter, spawn location.", [] { Open(M_MYPROPS); }});
        items.push_back({"Businesses", ">", "Supplies, product, cargo and safes.", [] { Open(M_BIZ); }});
        items.push_back({"Real Estate", ">", "Dynasty 8 and Maze Bank Foreclosures: homes, offices and businesses.", [] { Open(M_REALESTATE); }});
        items.push_back({"Vehicle Websites", ">", "Every Online vehicle: Legendary, SSASA, Warstock, Elitas, Docktease.", [] { Open(M_SITES); }});
        items.push_back({"Internet", "", "The browser, like your phone's.", [] { CloseMenu(); if (!g_realWebDefault || !RealWebOpen("WWW_EYEFIND_INFO")) OpenInternet(); }});
        if (MapPack()) items.push_back({"Isla Neon", ">", "Your island from goricito.cc, in the ocean west of Los Santos.", [] { Open(M_ISLAND); }});
        break;
    }
    case M_INV:   // Interaction.inc has the pages
        title = "Interaction Menu"; sub = "HEALTH AND AMMO";
        items.push_back({"Snacks", ">", "Eat a snack to get some health back.", [] { Open((MenuId)1230); }});
        items.push_back({"Body Armor", ">", "Wear the armor you carry.", [] { Open((MenuId)1231); }});
        items.push_back({"Ammo", ">", "Buy ammo for your weapons.", [] { Open((MenuId)1232); }});
        break;
    case M_VEH:
        title = "Vehicles"; sub = "PERSONAL VEHICLES (" + std::to_string(g_garage.size()) + ")";
        if (Exists(g_personal)) items.push_back({"Return Personal Vehicle", "", "Stores it (with all its mods) back in its garage.", [] { StorePersonal(true); }});
        if (Exists(g_personal)) items.push_back({"Remote Functions", ">", "Engine, lights and doors of your personal vehicle.", [] { Open((MenuId)1233); }});
        if (g_garage.empty()) items.push_back({"(no vehicles)", "", "Buy vehicles on the vehicle websites.", [] {}});
        for (int i = 0; i < (int)g_garage.size(); ++i) {
            bool out = i == g_personalIdx && Exists(g_personal);
            std::string where = GarageLabel(g_garage[i].prop);
            items.push_back({CarName(g_garage[i].model), out ? "Out" : "Request", "Your mechanic delivers it. Stored at " + where + ".", [i] { CloseMenu(); RequestVehicle(i); }});
        }
        if (!g_garage.empty()) items.push_back({"Sell Vehicles", ">", "Sell back for half the price.", [] { Open(M_SELL); }});
        break;
    case M_SELL:
        title = "Sell Vehicles"; sub = "SELL (50%)";
        for (int i = 0; i < (int)g_garage.size(); ++i) {
            const CatCar *d = FindCar(g_garage[i].model);
            int value = (d ? d->price : 20000) / 2;
            items.push_back({"Sell " + CarName(g_garage[i].model), Money(value), "Gone for good.", [i, value] {
                if (i == g_personalIdx) StorePersonal(false);
                ClearGarageCars(0);
                if (g_garProp >= 0) g_garProp = -1;
                g_garage.erase(g_garage.begin() + i);
                if (g_personalIdx == i) g_personalIdx = -1; else if (g_personalIdx > i) g_personalIdx--;
                AddCash(value); Save();
                Notify("Sold for ~g~" + Money(value));
                g_stack.back().sel = 0;
            }});
        }
        break;
    case M_SITES:
        title = "Internet"; sub = "VEHICLE WEBSITES";
        for (int s = 0; s < SITE_COUNT; ++s) {
            int n = 0; for (auto &c : g_cat) if (SiteOf(c) == s) n++;
            items.push_back({SITE_NAMES[s], std::to_string(n), "", [s] { Open(M_SITE, s); }});
        }
        break;
    case M_SITE: {
        title = SITE_NAMES[f.param]; sub = "CATEGORIES";
        int counts[23] = {0};
        for (auto &c : g_cat) if (SiteOf(c) == f.param && c.cls >= 0 && c.cls < 23) counts[c.cls]++;
        for (int k = 0; k < 23; ++k) if (counts[k]) { int p = f.param * 64 + k; items.push_back({CLASS_NAMES[k], std::to_string(counts[k]), "", [p] { Open(M_SITECLASS, p); }}); }
        break;
    }
    case M_SITECLASS: {
        int site = f.param / 64, cls = f.param % 64;
        title = SITE_NAMES[site]; sub = CLASS_NAMES[cls];
        for (auto &c : g_cat) {
            if (SiteOf(c) != site || c.cls != cls) continue;
            const CatCar *pc = &c;
            items.push_back({c.name, Money(c.price), c.weapon ? "Weaponized. Delivered to your garage." : "Delivered to your garage.", [pc] { BuyCar(pc); }});
        }
        break;
    }
    case M_REALESTATE: {
        title = "Real Estate"; sub = "DYNASTY 8 / MAZE BANK FORECLOSURES";
        static const int order[] = {T_APT, T_HOUSE, T_MANSION, T_PENTHOUSE, T_OFFICE, T_CLUB, T_METH, T_WEED, T_COKE, T_CASH, T_DOCS, T_BUNKER, T_HANGAR,
                                    T_FACILITY, T_NIGHTCLUB, T_ARCADE, T_AUTOSHOP, T_AGENCY, T_VEHWARE, T_KOSATKA,
                                    T_SALVAGE, T_BAIL, T_GARMENT, T_CARWASH, T_WEEDSHOP, T_HELITOURS, T_ARENAWS};
        for (int t : order) {
            int n = 0, owned = 0;
            for (int i = 0; i < NPROPS; ++i) if (PROPS[i].type == t) { n++; if (Owns(PROPS[i].name)) owned++; }
            items.push_back({TYPES[t].label, std::to_string(owned) + "/" + std::to_string(n), TYPES[t].residence ? "Dynasty 8 Real Estate." : "Maze Bank Foreclosures.", [t] { Open(M_PTYPE, t); }});
        }
        break;
    }
    case M_PTYPE:
        title = TYPES[f.param].label; sub = TYPES[f.param].residence ? "DYNASTY 8" : "MAZE BANK FORECLOSURES";
        for (int i = 0; i < NPROPS; ++i) {
            if (PROPS[i].type != f.param) continue;
            bool owned = Owns(PROPS[i].name);
            if (owned) items.push_back({PROPS[i].name, "OWNED", "Fast travel there.", [i] { CloseMenu(); GoToProperty(i); }});
            else items.push_back({PROPS[i].name, Money(PROPS[i].price), "Buy it. Select again after buying to travel there.", [i] { BuyProperty(i); }});
        }
        break;
    case M_MYPROPS:
        title = "My Properties"; sub = "OWNED";
        if (g_props.empty()) items.push_back({"(you own nothing yet)", "", "Buy on Real Estate.", [] {}});
        for (auto &o : g_props) {
            int i = FindProp(o);
            if (i < 0) continue;
            items.push_back({PROPS[i].name, g_spawnProp == o ? "SPAWN" : "", TYPES[PROPS[i].type].label, [i] { Open(M_PROP, i); }});
        }
        break;
    case M_PROP: {
        int i = f.param;
        title = PROPS[i].name; sub = TYPES[PROPS[i].type].label;
        items.push_back({"Fast Travel", "", "Go to the entrance.", [i] { CloseMenu(); GoToProperty(i); }});
        if (PropInterior(i)) items.push_back({"Go Inside", "", "Straight into the interior.", [i] { CloseMenu(); EnterProperty(i); }});
        if (GarageSlots(i) > 0) items.push_back({"Go to the Garage", std::to_string(CountIn(PROPS[i].name)) + "/" + std::to_string(GarageSlots(i)), "Your stored vehicles. Pick one and drive out.", [i] { CloseMenu(); EnterGarage(i, 0); }});
        if (PROPS[i].type != T_KOSATKA && PROPS[i].type != T_VILLA)
            items.push_back({"Set Waypoint", "", "Mark the entrance on the map.", [i] { Vec3 e = PropExt(i); N(N_SET_NEW_WAYPOINT, e.x, e.y); Notify("Waypoint set."); }});
        if (TYPES[PROPS[i].type].residence)
            items.push_back({"Set as Spawn Location", g_spawnProp == PROPS[i].name ? "SET" : "", "Respawn here after being wasted.", [i] { g_spawnProp = PROPS[i].name; Save(); RefreshPropertyBlips(); Notify("Spawn location set."); }});
        if (TYPES[PROPS[i].type].business) items.push_back({"Manage Business", ">", "", [i] { Open(M_BIZONE, i); }});
        if (PROPS[i].type != T_VILLA) {
            int value = PROPS[i].price / 2;
            items.push_back({"Sell Property", Money(value), "Trade it back to the bank.", [i, value] {
                std::string n = PROPS[i].name;
                g_props.erase(std::remove(g_props.begin(), g_props.end(), n), g_props.end());
                g_biz.erase(std::remove_if(g_biz.begin(), g_biz.end(), [&](const BizState &b) { return b.prop == n; }), g_biz.end());
                for (auto &g : g_garage) if (g.prop == n) g.prop = "";
                if (g_spawnProp == n) g_spawnProp.clear();
                AddCash(value); Save(); RefreshPropertyBlips();
                Notify("Sold for ~g~" + Money(value));
                g_stack.pop_back(); if (!g_stack.empty()) g_stack.back().sel = 0;
            }});
        }
        break;
    }
    case M_BIZ:
        title = "Businesses"; sub = "OWNED BUSINESSES";
        for (auto &o : g_props) {
            int i = FindProp(o);
            if (i < 0 || !TYPES[PROPS[i].type].business) continue;
            items.push_back({PROPS[i].name, BizStatus(i), TYPES[PROPS[i].type].label, [i] { Open(M_BIZONE, i); }});
        }
        if (items.empty()) items.push_back({"(no businesses)", "", "Buy one on Real Estate (Maze Bank Foreclosures).", [] {}});
        break;
    case M_BIZONE: {
        int pi = f.param;
        BizState *b = BizOf(PROPS[pi].name);
        if (!b) { BizState nb; nb.prop = PROPS[pi].name; g_biz.push_back(nb); b = &g_biz.back(); }
        int type = PROPS[pi].type;
        title = PROPS[pi].name; sub = TYPES[type].label;
        bool here = g_inside == pi;
        if (const BizInfo *p = ProductionOf(type)) {
            int value = (int)(p->fullValue * b->stock / 100.f);
            items.push_back({std::string(p->product) + " stock", std::to_string((int)b->stock) + "%", "Worth " + Money(value) + " right now.", [] {}});
            items.push_back({"Supplies", std::to_string((int)b->supplies) + "%", "100% supplies makes half a full stock.", [] {}});
            items.push_back({"Buy Supplies", Money(SUPPLY_COST), "Fills the supplies right away.", [pi] {
                BizState *s = BizOf(PROPS[pi].name);
                if (s && s->supplies >= 99.f) { Notify("Supplies are already full."); return; }
                PayWhat what("business supplies (property)");
                if (s && Pay(SUPPLY_COST)) { s->supplies = 100.f; Save(); Notify("Supplies delivered."); }
            }});
            items.push_back({"Steal Supplies", "", "Free, but a rival gang guards them (+40%).", [pi] { CloseMenu(); StealSupplies(pi); }});
            items.push_back({"Sell Product", Money(value), "Deliver it to the buyers.", [pi] { CloseMenu(); SellProduct(pi); }});
        } else if (IsCargo(type)) {
            int n = (int)b->stock;
            items.push_back({type == T_VEHWARE ? "Vehicles in stock" : "Crates in stock", std::to_string(n) + "/" + std::to_string(CargoMaxP(pi)), "", [] {}});
            items.push_back({type == T_VEHWARE ? "Source Vehicle" : "Source Cargo", "", "Steal more stock.", [pi] { CloseMenu(); SourceCargo(pi); }});
            int value = CargoTotal(pi, n);
            items.push_back({type == T_VEHWARE ? "Export Vehicle" : "Sell Cargo", Money(value), "Deliver to the buyer.", [pi] { CloseMenu(); SellCargo(pi); }});
        }
        int perDay, cap; SafeIncome(type, perDay, cap);
        if (perDay) {
            items.push_back({"Safe", Money(b->safe), "Earns " + Money(perDay) + " every in-game day (48 min). Max " + Money(cap) + ".", [] {}});
            if (!PropInterior(pi)) here = Dist(Pos(Me()), PropExt(pi)) < 15.f;   // run from the front door (no interior)
            items.push_back({"Collect Safe", "", here ? "Take the money." : PropInterior(pi) ? "You must be inside the property." : "Go to its front door.", [pi, here] {
                BizState *s = BizOf(PROPS[pi].name);
                if (!here) { Notify(PropInterior(pi) ? "~r~Go inside the property to open the safe." : "~r~Go to the business's front door to collect."); return; }
                if (!s || s->safe <= 0) { Notify("The safe is empty."); return; }
                AddCash(s->safe); Notify("Collected ~g~" + Money(s->safe)); s->safe = 0; Save();
            }});
        }
        if (type == T_AUTOSHOP) items.push_back({"Client Job", "", "Deliver a customer's car.", [pi] { CloseMenu(); ClientJob(pi); }});
        if (type == T_AGENCY) items.push_back({"Security Contract", "", "Rescue a VIP client.", [pi] { CloseMenu(); ClientJob(pi); }});
        if (type == T_DATACENTER) items.push_back({"Hacking Contract", "", "Break into a corporate server for a client.", [pi] { CloseMenu(); HackContract(pi); }});
        if (type == T_SALVAGE) items.push_back({"Salvage Yard Robbery", "", "Steal a high-end car from a gang garage and salvage it.", [pi] { CloseMenu(); SalvageRobbery(pi); }});
        if (type == T_BAIL) items.push_back({"Bounty Target", "", "Bring a bail jumper in alive.", [pi] { CloseMenu(); BountyTarget(pi); }});
        if (type == T_GARMENT) items.push_back({"Darnell Inc.", "", "Open The FIB Files: Jodi's preps and finales.", [pi] { CloseMenu(); BizOpenDarnell(-2); }});
        break;
    }
    case M_HEISTS:
        title = "Heists"; sub = "LESTER";
        for (int h = 0; h < NHEISTS; ++h) {
            std::string why;
            bool ok = HeistUnlocked(h, why);
            int st = g_heistStage[h];
            std::string right = !ok ? "LOCKED" : st == HEISTS[h].stages - 1 ? "FINALE" : std::string("PREP ") + std::to_string(st + 1) + "/" + std::to_string(HEISTS[h].stages - 1);
            std::string desc = std::string(HEISTS[h].desc) + " Next: " + HEISTS[h].stageNames[st] + ". Payout " + Money(HEISTS[h].payout) +
                               (st == 0 ? ", setup " + Money(HEISTS[h].fee) : "") + "." + (ok ? "" : " " + why);
            items.push_back({HEISTS[h].name, right, desc, [h] { CloseMenu(); OpenHeistCorona(h); }});
        }
        break;
    case M_ISLAND: {
        title = "Isla Neon"; sub = "GORICITO.CC";
        int vi = FindProp("Isla Neon Villa");
        items.push_back({"Travel to Isla Neon", "", "Lands you on the main road of the island.", [] { CloseMenu(); IslandArrive(ISLAND_SPAWN[0], ISLAND_SPAWN[1], ISLAND_SPAWN[2], ISLAND_SPAWN[3]); }});
        items.push_back({"Go to My Villa", "", "Your Franklin-style house under the \"My house\" pin.", [vi] { CloseMenu(); GoToProperty(vi); }});
        items.push_back({"Volcano Lookout", "", "", [] { CloseMenu(); IslandArrive(ISLAND_LOOKOUT[0], ISLAND_LOOKOUT[1], ISLAND_LOOKOUT[2], 0.f); }});
        items.push_back({"Time Trial: Coast Road", g_bestTrial ? FormatTime(g_bestTrial) : "", "Race around the island against the clock. Needs a vehicle.", [] { CloseMenu(); StartTimeTrial(); }});
        items.push_back({"Skydive over the Volcano", Money(500), "Jump from 1,200 m and land on the lookout.", [] { CloseMenu(); StartSkydive(); }});
        items.push_back({"Rent a Jet Ski", Money(250), "Waiting at the end of the pier.", [] { CloseMenu(); RentJetSki(); }});
        items.push_back({"Beach Party", "", "A DJ and a crowd at the central plaza for 10 minutes.", [] { CloseMenu(); StartParty(); }});
        items.push_back({"Set Waypoint", "", "", [] { N(N_SET_NEW_WAYPOINT, ISLAND_CX, ISLAND_CY); Notify("Waypoint set."); }});
        items.push_back({"Island Life", g_optIsland ? "ON" : "OFF", "Traffic, people and parked vehicles on the island.", [] { g_optIsland = !g_optIsland; Save(); }});
        break;
    }
    case M_SERVICES:
        title = "Services"; sub = "CONTACTS";
        SpvServiceItems(items);
        AcidServiceItems(items);
        items.push_back({"Lester's Jobs", ">", "Lester's contact missions, by rank.", [] { Open((MenuId)(CMM_CONTACT + 6)); }});
        items.push_back({"Lester: Remove Wanted Level", "$500/star", "Lester makes the cops lose you.", [] {
            int stars = N<int>(N_GET_PLAYER_WANTED_LEVEL, Player());
            if (stars == 0) { Notify("Lester: \"You're not wanted. Stop wasting my time.\""); return; }
            if (g_mActive) { Notify("Lester: \"Not during a job. Lose them yourself.\""); return; }
            PayWhat what("Lester service (contact)");
            if (Pay(500 * stars)) { N(N_CLEAR_PLAYER_WANTED_LEVEL, Player()); Notify("Lester: \"Done. The cops lost you.\""); }
        }});
        items.push_back({"Ammu-Nation: Ammo Drop", Money(1000), "Refills ammo for all your weapons.", [] {
            PayWhat what("ammo drop (contact service)");
            if (!Pay(1000)) return;
            static const char *weapons[] = {"weapon_pistol", "weapon_combatpistol", "weapon_appistol", "weapon_pistol50", "weapon_heavypistol", "weapon_revolver",
                "weapon_microsmg", "weapon_smg", "weapon_assaultsmg", "weapon_combatpdw", "weapon_mg", "weapon_combatmg", "weapon_assaultrifle", "weapon_carbinerifle",
                "weapon_advancedrifle", "weapon_specialcarbine", "weapon_bullpuprifle", "weapon_pumpshotgun", "weapon_sawnoffshotgun", "weapon_assaultshotgun",
                "weapon_heavyshotgun", "weapon_sniperrifle", "weapon_heavysniper", "weapon_marksmanrifle", "weapon_grenadelauncher", "weapon_rpg", "weapon_minigun",
                "weapon_grenade", "weapon_stickybomb", "weapon_molotov", "weapon_smokegrenade"};
            int me = Me();
            for (const char *w : weapons) { uint32_t h = Joaat(w); if (NB(N<int>(N_HAS_PED_GOT_WEAPON, me, h, 0))) N(N_ADD_AMMO_TO_PED, me, h, 9999); }
            Notify("Ammo refilled.");
        }});
        items.push_back({"GPS: Nearest LS Customs", "", "Sell stolen cars there.", [] {
            static const float shops[][2] = {{-365.4f, -131.8f}, {731.8f, -1088.9f}, {-1155.5f, -2005.4f}, {1175.0f, 2640.0f}, {110.9f, 6626.4f}};
            Vec3 me = Pos(Me()); int best = 0; float bd = 1e9f;
            for (int i = 0; i < 5; ++i) { float d = Dist2(me, V3(shops[i][0], shops[i][1], 0.f)); if (d < bd) { bd = d; best = i; } }
            N(N_SET_NEW_WAYPOINT, shops[best][0], shops[best][1]);
            Notify("Waypoint set.");
        }});
        if (Owns("Kosatka")) items.push_back({"Kosatka: Travel to Cayo Perico", "", "Drops you at the Cayo Perico airstrip.", [] { CloseMenu(); TravelCayo(4494.f, -4525.f, 4.4f, 290.f, nullptr); }});
        break;
    case M_BLIPS:
        title = "Map Blip Options"; sub = "MAP BLIP OPTIONS";
        items.push_back({"Jobs", ">", "Show or hide the Jobs on the map.", [] { Open(M_HIDEJOBS); }});
        break;
    case M_HIDEJOBS: {
        title = "Hide Jobs"; sub = "HIDE JOBS";
        auto change = [](int bits) { g_hideJobs = bits; g_wjobReset = true; Save(); };
        items.push_back({"All Jobs", g_hideJobs == 7 ? "Hide" : g_hideJobs ? "Custom" : "Show", "Show or hide all the Jobs on the map.", [change] { change(g_hideJobs == 7 ? 0 : 7); }, nullptr, [change](int) { change(g_hideJobs == 7 ? 0 : 7); }});
        const char *names[] = {"Races", "Survivals", "Deathmatches"};
        for (int i = 0; i < 3; ++i)
            items.push_back({names[i], g_hideJobs >> i & 1 ? "Hide" : "Show", std::string("Show or hide the ") + names[i] + " on the map.", [change, i] { change(g_hideJobs ^ (1 << i)); }, nullptr, [change, i](int) { change(g_hideJobs ^ (1 << i)); }});
        break;
    }
    case M_QUICK:   // the phone's Quick Job app
        title = "Quick Job"; sub = "JOB TYPE";
        items.push_back({"Random Job", "", "Join any open Job, or host one.", [] { CloseMenu(); PoQuick(-1); }});
        items.push_back({"Mission", "", "Join an open Mission, or host one.", [] { CloseMenu(); PoQuick(0); }});
        items.push_back({"Race", "", "Join an open Race, or host one.", [] { CloseMenu(); PoQuick(1); }});
        items.push_back({"Survival", "", "Join an open Survival, or host one.", [] { CloseMenu(); PoQuick(3); }});
        items.push_back({"Deathmatch", "", "Join an open Deathmatch, or host one.", [] { CloseMenu(); PoQuick(2); }});
        break;
    case M_JOBS: {
        title = "Jobs"; sub = "CO-OP JOBS";
        bool member = g_coop.id && !g_coop.hosting && g_coop.host != "you" && g_coop.status <= COOP_RUNNING;
        if (member) items.push_back({"Leave Job", "", "Stop following " + g_coop.host + "'s job (no payout).", [] { CoopJoin(0); CloseMenu(); }});
        for (const CorInvite &v : g_corInvites)
            items.push_back({v.title, "Invite", v.host + " invited you to this " + v.type + ".", [v] { CoronaAccept(v); }});
        for (const CoopJob &j : g_coopJobs) {
            if (j.host != "you" && g_coop.id != j.id && CoronaHidden(j.id)) continue;   // a closed lobby
            bool invited = false;
            for (const CorInvite &v : g_corInvites) if (v.job == j.id) invited = true;
            if (invited) continue;
            std::string state = j.status == COOP_LOBBY ? "starting" : "in progress";
            std::string players = std::to_string(j.members + 1) + (j.members ? " players" : " player");
            if (j.host == "you") { items.push_back({j.title, "Hosting", "Your job: " + players + ", " + state + ". Members follow your objective.", nullptr}); continue; }
            bool in = member && g_coop.id == j.id;
            unsigned id = j.id;
            items.push_back({j.title, in ? "Joined" : j.host, "Hosted by " + j.host + ": " + players + ", " + state + "." + (in ? "" : " Join and help to get a cut."),
                             [id, in] { if (!in) CoopJoin(id); CloseMenu(); }});
        }
        if (g_coopJobs.empty()) items.push_back({"No open jobs", "", "Start a mission (business, heist, client job...) and other players can join it here.", nullptr});
        break;
    }
    case M_OPTIONS:
        title = "Options"; sub = "SETTINGS";
        items.push_back({"Online Map", g_optMpMap ? "ON" : "OFF", "Loads the GTA Online map changes and interiors. Restart the game after turning it off.", [] {
            g_optMpMap = !g_optMpMap; Save();
            if (g_optMpMap) { N(N_ON_ENTER_MP); N(N_SET_INSTANCE_PRIORITY_MODE, 1); } else N(N_ON_ENTER_SP);
        }});
        items.push_back({"Isla Neon Life", g_optIsland ? "ON" : "OFF", "Traffic, people and parked vehicles on the island.", [] { g_optIsland = !g_optIsland; Save(); }});
        break;
    default:
        if (!CasinoMenu((int)f.id, title, sub, items) && !SpvMenu(f, title, sub, items) && !ShopsMenu(f, title, sub, items) && !BoutiqueMenu(f, title, sub, items) && !InteractionMenu(f, title, sub, items) && !OrgMenu(f, title, sub, items) && !JcMenu(f, title, sub, items) && !ImpromptuMenu(f, title, sub, items) && !ModShopMenu(f, title, sub, items) && !RacesMenu(f, title, sub, items) && !AcidMenu(f, title, sub, items) && !DmMenu(f, title, sub, items) && !ContactMenu(f, title, sub, items) && !SvMenu(f, title, sub, items) && !ArenaWarMenu(f, title, sub, items) && !YachtMenu(f, title, sub, items) && !AptMenu(f, title, sub, items)) GarageMenu((int)f.id, title, sub, items);
        break;
    }
}

static int g_navHeld = 0, g_navNext = 0;
// ---- Online's menu look (the shop / interaction menu library in am_pi_menu.ysc): a 0.225 wide column at the
// top-left of the safe zone; header: CommonMenu/Interaction_bgd with the player's name (or a shop's banner);
// subtitle bar with the section in blue and "n / N"; gradient_bgd rows, gradient_nav on the selected one;
// the up/down arrows when the list scrolls; the description box; Select / Back instructional buttons.
// the banner of a shop's menu, by its title; its submenus keep it
static const char *BannerFor(const std::string &title) {
    static const struct { const char *title, *banner; } B[] = {{"Ammu-Nation", "ShopUI_Title_GunClub"}, {"Cashier", "ShopUI_Title_Casino"}, {"Weapon Workshop", "ShopUI_Title_GR_GunMod"},
        {"Vehicle Workshop", "ShopUI_Title_IE_ModGarage"}, {"Arena War", "ShopUI_Title_ArenaWar"}, {"Hangar", "ShopUI_Title_SM_Hangar"}, {"Acid Lab", "ShopUI_Title_FreakShop"}, {"Dax", "ShopUI_Title_FreakShop"},
        {"Los Santos Customs", "ShopUI_Title_CarMod"}, {"Benny's", "ShopUI_Title_SuperMod"}, {"Heists", "ShopUI_Title_Heist"}};
    for (auto &b : B) if (title == b.title) return b.banner;
    return nullptr;
}
static std::vector<const char *> g_banners;   // of each open menu
static const char *MenuBanner(const std::string &title) {
    if (g_menuBanner) return g_menuBanner;
    size_t n = g_stack.size();
    if (!n) return nullptr;
    g_banners.resize(n, nullptr);
    const char *b = BannerFor(title);
    return g_banners[n - 1] = b ? b : n > 1 ? g_banners[n - 2] : nullptr;
}
static void MenuDraw(const Frame &f, const std::string &title, const std::string &sub, const std::vector<Item> &items) {
    N(N_REQUEST_STREAMED_TEXTURE_DICT, "CommonMenu", 0);
    bool cm = NB(N<int>(N_HAS_STREAMED_TEXTURE_DICT_LOADED, "CommonMenu"));
    float sz = N<float>(N_GET_SAFE_ZONE_SIZE); if (sz < 0.85f || sz > 1.f) sz = 1.f;
    const float m = (1.f - sz) * 0.5f, w = 0.225f, left = m + 0.016f, x = left + w / 2, rowH = 0.034722f, ts = 0.35f;
    float y = m + 0.018f;   // top edge of the next block
    // header
    const float hh = 0.0898f;
    const char *banner = MenuBanner(title);
    if (banner && NB(N<int>(N_HAS_STREAMED_TEXTURE_DICT_LOADED, banner))) {   // a shop's own banner
        N(N_DRAW_SPRITE, banner, banner, x, y + hh / 2, w, hh, 0.f, 255, 255, 255, 255, 0, 0);
    } else {
        if (banner) N(N_REQUEST_STREAMED_TEXTURE_DICT, banner, 0);
        if (cm) N(N_DRAW_SPRITE, "CommonMenu", "interaction_bgd", x, y + hh / 2, w, hh, 0.f, 255, 255, 255, 255, 0, 0);
        else Rect(x, y + hh / 2, w, hh, 25, 85, 160, 255);
        bool interaction = !g_stack.empty() && g_stack.front().id == M_MAIN;   // the Interaction Menu: the player's name, like Online's
        if (interaction && g_myName.empty() && LO().getPlayerName) { char b[64] = {0}; LO().getPlayerName(b, sizeof b); g_myName = b; }
        std::string head = interaction && !g_myName.empty() ? g_myName : title;
        float hs = head.size() > 20 ? 0.6f : head.size() > 16 ? 0.67f : 0.75f;
        Text(head, left + 0.012f, y + hh / 2 - hs * 0.037f, hs, 0, 255, 255, 255, 255, 1);
    }
    y += hh;
    // subtitle: section in blue, "n / N"
    Rect(x, y + rowH / 2, w, rowH, 0, 0, 0, 255);
    std::string s = banner && !g_menuBanner && !BannerFor(title) ? title : sub;   // under a shop's banner: the page's own name
    for (char &c : s) c = (char)toupper((unsigned char)c);
    Text(s, left + 0.005f, y + 0.0045f, ts, 0, 93, 182, 229, 255, 1);
    Text(std::to_string(f.sel + 1) + " / " + std::to_string(items.size()), x, y + 0.0045f, ts, 0, 93, 182, 229, 255, 2, left + w - 0.005f);
    y += rowH;
    // rows
    const int visible = banner ? 10 : 7;
    int first = f.sel - visible + 1; if (first < 0) first = 0;
    int shown = std::min(visible, (int)items.size() - first);
    if (cm) N(N_DRAW_SPRITE, "CommonMenu", "gradient_bgd", x, y + rowH * shown / 2, w, rowH * shown, 0.f, 255, 255, 255, 255, 0, 0);
    else Rect(x, y + rowH * shown / 2, w, rowH * shown, 0, 0, 0, 160);
    for (int i = first; i < first + shown; ++i) {
        const Item &it = items[i];
        bool sel = i == f.sel, off = !it.act && !it.cycle;
        if (sel) {
            if (cm) N(N_DRAW_SPRITE, "CommonMenu", "gradient_nav", x, y + rowH / 2, w, rowH, 0.f, 255, 255, 255, 255, 0, 0);
            else Rect(x, y + rowH / 2, w, rowH, 245, 245, 245, 255);
        }
        int c = sel ? 0 : off ? 155 : 245;
        std::string label = it.label.size() > 38 ? it.label.substr(0, 37) + "." : it.label;
        Text(label, left + 0.005f, y + 0.0045f, ts, 0, c, c, c, 255, 1);
        std::string r = it.right;
        if (r == ">") r.clear();   // Online's menus show no arrow for a submenu
        else if (r.size() > 2 && r.compare(r.size() - 2, 2, " >") == 0 && r[0] != '<') r = r.substr(0, r.size() - 2);
        bool list = r.size() > 4 && r[0] == '<' && r.back() == '>';
        if (list && sel && cm) {   // the left / right arrows around the value
            std::string v = r.substr(2, r.size() - 4);
            float vw = 0.f;
            N(N_BEGIN_TEXT_COMMAND_GET_SCREEN_WIDTH_OF_DISPLAY_TEXT, "STRING"); N(N_ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME, v.c_str());
            N(N_SET_TEXT_FONT, 0); N(N_SET_TEXT_SCALE, ts, ts);
            vw = N<float>(N_END_TEXT_COMMAND_GET_SCREEN_WIDTH_OF_DISPLAY_TEXT, 1);
            float rx = left + w - 0.016f;
            Text(v, x, y + 0.0045f, ts, 0, 0, 0, 0, 255, 2, rx);
            N(N_DRAW_SPRITE, "CommonMenu", "arrowright", rx + 0.0075f, y + rowH / 2, 0.0115f, 0.0204f, 0.f, 0, 0, 0, 255, 0, 0);
            N(N_DRAW_SPRITE, "CommonMenu", "arrowleft", rx - vw - 0.0075f, y + rowH / 2, 0.0115f, 0.0204f, 0.f, 0, 0, 0, 255, 0, 0);
        } else if (r.size() > 1 && r[0] == '#') {   // an icon of the game's shops: "#clothing", "#garage"...; "#tick" has one version
            std::string tex = r == "#tick" ? "shop_tick_icon" : "shop_" + r.substr(1) + "_icon_" + (sel ? "b" : "a");
            int k = r == "#tick" && sel ? 0 : 255;
            if (cm) N(N_DRAW_SPRITE, "CommonMenu", tex.c_str(), left + w - 0.0135f, y + rowH / 2, 0.0235f, 0.0418f, 0.f, k, k, k, 255, 0, 0);
        } else if (!r.empty()) {
            if (list) r = r.substr(2, r.size() - 4);
            Text(r, x, y + 0.0045f, ts, 0, c, c, c, 255, 2, left + w - 0.005f);
        }
        y += rowH;
    }
    // up / down arrows when the list scrolls
    if ((int)items.size() > visible) {
        Rect(x, y + rowH / 2, w, rowH, 0, 0, 0, 204);
        if (cm) N(N_DRAW_SPRITE, "CommonMenu", "shop_arrows_upanddown", x, y + rowH / 2, 0.0156f, 0.0347f, 0.f, 255, 255, 255, 255, 0, 0);
        y += rowH;
    }
    // description
    const std::string &d = items[f.sel].desc;
    if (!d.empty()) {
        y += 0.0028f;
        Rect(x, y + 0.0014f, w, 0.0028f, 0, 0, 0, 255);
        y += 0.0028f;
        int lines = TextLines(d, left + 0.005f, y + 0.005f, ts, left + 0.005f, left + w - 0.005f);
        float dh = 0.011f + 0.0262f * lines;
        if (cm) N(N_DRAW_SPRITE, "CommonMenu", "gradient_bgd", x, y + dh / 2, w, dh, 0.f, 255, 255, 255, 255, 0, 0);
        else Rect(x, y + dh / 2, w, dh, 0, 0, 0, 160);
        TextLong(d, left + 0.005f, y + 0.004f, ts, 255, 255, 255, left + 0.005f, left + w - 0.005f);
        y += dh;
    }
    BoutiquePalette(left, y, w); AmmuStats(left, y, w);
    if (g_menuTurn) Buttons({{202, "Back"}, {201, "Select"}, {206, "Turn"}, {205, "Turn"}}); else MenuButtons();
}
static int g_navRepeats = 0;
static void MenuTick() {
    if (!g_menuOpen || g_stack.empty()) return;
    // what the game may still hear meanwhile: ControlsTick (Controls.inc)
    N(N_HIDE_HELP_TEXT_THIS_FRAME);
    N(N_SHOW_HUD_COMPONENT_THIS_FRAME, 3);

    Frame &f = g_stack.back();
    std::string title, sub; std::vector<Item> items;
    BuildMenu(f, title, sub, items);
    if (g_stack.empty() || &g_stack.back() != &f) return;
    if (items.empty()) items.push_back({"(nothing here)", "", "", [] {}});
    if (f.sel >= (int)items.size()) f.sel = (int)items.size() - 1;
    {
        long long key = ((long long)g_stack.size() << 48) ^ ((long long)f.id << 32) ^ ((long long)(f.param & 0xffff) << 16) ^ (long long)f.sel;
        if (key != g_hoverKey && g_navRepeats < 2) { g_hoverKey = key;   // a held key flies past the rows: shown when it stops
            if (items[f.sel].hover) items[f.sel].hover(); }
    }

    // Input (keyboard arrows/Enter/Backspace or pad), with auto-repeat
    int now = Now();
    bool up = PadHeld(188), down = PadHeld(187);
    bool left = PadHeld(189), right = PadHeld(190);
    if (up || down) {
        if (!g_navHeld || now >= g_navNext) {
            f.sel = (f.sel + (down ? 1 : -1) + (int)items.size()) % (int)items.size();
            Sound("NAV_UP_DOWN", "HUD_FRONTEND_DEFAULT_SOUNDSET");
            g_navRepeats = g_navHeld ? g_navRepeats + 1 : 0;
            g_navNext = now + (!g_navHeld ? 350 : g_navRepeats > 25 ? 33 : 70);
            g_navHeld = 1;
        }
    } else if ((left || right) && items[f.sel].cycle) {   // "< value >" rows: left / right
        if (!g_navHeld || now >= g_navNext) {
            items[f.sel].cycle(right ? 1 : -1);
            Sound("NAV_LEFT_RIGHT", "HUD_FRONTEND_DEFAULT_SOUNDSET");
            g_navNext = now + (g_navHeld ? 120 : 350);
            g_navHeld = 1;
        }
    } else g_navHeld = g_navRepeats = 0;
    if (PadJust(201)) {
        Sound("SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET");
        std::function<void()> act = items[f.sel].act;
        if (act) act();
        return;
    }
    if (PadJust(202) || NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 0, 199)) || NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 0, 200))) {
        Sound("BACK", "HUD_FRONTEND_DEFAULT_SOUNDSET");
        if (g_menuBackHook && g_menuBackHook(f)) return;
        g_stack.pop_back();
        g_hoverKey = -1;
        if (g_stack.empty()) g_menuOpen = false;
        return;
    }

    MenuDraw(f, title, sub, items);
}

// ---------------------------------------------------------------- Living world + events
static void LivingWorld() {
    N(N_SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME, 1.5f);
    N(N_SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME, 1.5f);
    N(N_SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME, 1.3f);
    N(N_SET_PED_DENSITY_MULTIPLIER_THIS_FRAME, 1.4f);
    N(N_SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME, 1.4f, 1.4f);
    N(N_SET_WANTED_LEVEL_MULTIPLIER, 1.3f);
    N(N_SET_DISPATCH_COPS_FOR_PLAYER, Player(), 1);
}

static int g_truck = 0, g_truckDriver = 0, g_truckBlip = 0, g_truckEnds = 0;
static int g_crate = 0, g_crateBlip = 0, g_crateEnds = 0, g_nextEvent = 0;

static void EndTruck() {
    RemoveBlip(g_truckBlip);
    if (Exists(g_truck)) N(N_SET_ENTITY_AS_NO_LONGER_NEEDED, &g_truck);
    if (Exists(g_truckDriver)) N(N_SET_ENTITY_AS_NO_LONGER_NEEDED, &g_truckDriver);
    g_truck = g_truckDriver = 0;
}
static void EndCrate() {
    RemoveBlip(g_crateBlip);
    if (Exists(g_crate)) { N(N_SET_ENTITY_AS_MISSION_ENTITY, g_crate, 1, 1); N(N_DELETE_OBJECT, &g_crate); }
    g_crate = 0;
}
static void StartTruck() {
    int me = Me(); Vec3 p = Pos(me); Vec3 fwd = N<Vec3>(N_GET_ENTITY_FORWARD_VECTOR, me);
    float side = Rand(2) ? 120.f : -120.f;
    Vec3 out{}; float h = 0.f;
    if (!NB(N<int>(N_GET_CLOSEST_VEHICLE_NODE_WITH_HEADING, p.x + fwd.x * 250.f - fwd.y * side, p.y + fwd.y * 250.f + fwd.x * side, p.z, &out, &h, 1, 3.0f, 0.0f))) return;
    uint32_t vm = Joaat("stockade"), pm = Joaat("s_m_m_security_01");
    if (!LoadModel(vm) || !LoadModel(pm)) return;
    g_truck = N<int>(N_CREATE_VEHICLE, vm, out.x, out.y, out.z, h, 0, 0, 0);
    if (!g_truck) return;
    N(N_SET_ENTITY_AS_MISSION_ENTITY, g_truck, 1, 1);
    g_truckDriver = N<int>(N_CREATE_PED_INSIDE_VEHICLE, g_truck, 26, pm, -1, 0, 0);
    N(N_SET_MODEL_AS_NO_LONGER_NEEDED, vm); N(N_SET_MODEL_AS_NO_LONGER_NEEDED, pm);
    if (g_truckDriver) N(N_TASK_VEHICLE_DRIVE_WANDER, g_truckDriver, g_truck, 15.0f, 786603);
    g_truckBlip = AddBlip(g_truck, 67, 2, "Armored Truck");
    g_truckEnds = Now() + 600000;
    Subtitle("An ~g~Armored Truck~s~ is on the move. Blow its back doors open for the cash.", 7000);
    Notify("~g~Armored Truck~s~ spotted. Check your map.");
}
static void StartCrate() {
    int me = Me(); Vec3 p = Pos(me);
    float a = (float)Rand(6283) / 1000.f;
    Vec3 out{};
    if (!NB(N<int>(N_GET_SAFE_COORD_FOR_PED, p.x + std::cos(a) * 400.f, p.y + std::sin(a) * 400.f, p.z, 1, &out, 16))) return;
    uint32_t cm = Joaat("prop_mil_crate_01");
    if (!LoadModel(cm)) return;
    g_crate = N<int>(N_CREATE_OBJECT, cm, out.x, out.y, out.z, 0, 0, 0);
    N(N_SET_MODEL_AS_NO_LONGER_NEEDED, cm);
    if (!g_crate) return;
    N(N_SET_ENTITY_AS_MISSION_ENTITY, g_crate, 1, 1);
    g_crateBlip = AddBlip(g_crate, 306, 2, "Crate Drop");
    g_crateEnds = Now() + 600000;
    Subtitle("A ~g~Crate Drop~s~ has landed. Get to it first!", 7000);
}
static void Events() {
    int me = Me(); Vec3 mp = Pos(me);
    if (g_truck) {
        bool gone = !Exists(g_truck);
        bool robbed = !gone && (Dead(g_truck) || NB(N<int>(N_IS_VEHICLE_DOOR_DAMAGED, g_truck, 2)) || NB(N<int>(N_IS_VEHICLE_DOOR_DAMAGED, g_truck, 3)));
        if (robbed && Dist(Pos(g_truck), mp) < 60.f) {
            int cash = 5000 + Rand(10000);
            AddCash(cash);
            if (N<int>(N_GET_PLAYER_WANTED_LEVEL, Player()) < 2) { N(N_SET_PLAYER_WANTED_LEVEL, Player(), 2, 0); N(N_SET_PLAYER_WANTED_LEVEL_NOW, Player(), 0); }
            Subtitle("~g~Armored Truck robbed: +" + Money(cash), 5000);
            GiveRP(250, "armored truck");
            EndTruck();
        } else if (gone || Now() > g_truckEnds) EndTruck();
    }
    if (g_crate) {
        if (!Exists(g_crate) || Now() > g_crateEnds) EndCrate();
        else if (Dist(Pos(g_crate), mp) < 2.5f) {
            int cash = 2000 + Rand(4000);
            AddCash(cash);
            static const char *loot[] = {"weapon_assaultrifle", "weapon_carbinerifle", "weapon_smg", "weapon_pumpshotgun", "weapon_sniperrifle", "weapon_rpg"};
            N(N_GIVE_WEAPON_TO_PED, me, Joaat(loot[Rand(6)]), 250, 0, 1);
            Subtitle("~g~Crate Drop collected: +" + Money(cash) + " and a weapon", 5000);
            GiveRP(200, "crate drop");
            EndCrate();
        }
    }
    if (!g_truck && !g_crate && !g_mActive && !InActivity() && !CoronaActive() && Now() > g_nextEvent && !Dead(me) && !IslandNear(mp, 800.f)) {
        g_nextEvent = Now() + 600000 + Rand(480000);
        if (Rand(2)) StartTruck(); else StartCrate();
    }
}

// RP for kills and escaping the cops; respawn at your home
static std::set<int> g_counted;
static int g_lastScan = 0, g_maxWanted = 0;
static bool g_wasDead = false;
static void Progress() {
    int me = Me();
    if (Now() - g_lastScan > 500) {
        g_lastScan = Now();
        static int peds[1024];
        int n = shv_worldGetAllPeds(peds, 1024);
        for (int i = 0; i < n; ++i) {
            int p = peds[i];
            if (p == me || !Dead(p) || g_counted.count(p)) continue;
            if (N<int>(N_GET_PED_SOURCE_OF_DEATH, p) != me) continue;
            g_counted.insert(p);
            int type = N<int>(N_GET_PED_TYPE, p);
            GiveRP(type == 6 || type == 27 ? 25 : 10, nullptr);
        }
        if (g_counted.size() > 600) g_counted.clear();
    }
    int wanted = N<int>(N_GET_PLAYER_WANTED_LEVEL, Player());
    if (wanted > g_maxWanted) g_maxWanted = wanted;
    static int greyedAt = -100000;   // escaping means the stars went grey first; GodEye clearing them does not pay
    if (wanted > 0 && NB(N<int>(N_ARE_PLAYER_STARS_GREYED_OUT, Player()))) greyedAt = Now();
    bool dead = Dead(me);
    if (wanted == 0 && g_maxWanted > 0 && !dead) { if (!g_mActive && Now() - greyedAt < 3000) GiveRP(100 * g_maxWanted, "lost the cops"); g_maxWanted = 0; }
    if (dead) { g_wasDead = true; g_maxWanted = 0; g_inside = -1; }
    else if (g_wasDead) {
        g_wasDead = false;
        int i = FindProp(g_spawnProp);
        if (i >= 0 && Owns(g_spawnProp) && !InActivity()) {   // in a job you respawn in it (a deathmatch's arena, a survival...), as in Online
            Wait(1500);
            if (PropInterior(i) && PROPS[i].type != T_VILLA) EnterProperty(i); else GoToProperty(i);
        }
    }
}

#include "Traffic.inc"
#include "Controls.inc"   // what the game may still hear while one of the menus is up
#include "EngineOnline.inc"   // the engine's story-mode wheels, colours, bars and abilities
#include "IslandWater.inc"    // Isla Neon's real water in the pools, calm sea, lava
#include "StoryScripts.inc"   // story mode's own scripts, stopped while YOU plays
#include "OnlineMap.inc"      // every building in GTA Online's state while YOU plays
#include "Knoway.inc"

// Isla Neon's map is part of the game's own map tiles (IslandBuilder MapVec.cs, tools_mapvec.py)
// ---------------------------------------------------------------- Mile High Club: the finished tower replaces the construction site
static void MhcInit() {
    if (!MapPack()) return;   // the construction site stays as the game has it
    int n = 0;
    N(N_CREATE_MODEL_HIDE, -218.8f, -1074.f, 26.6f, 250.f, 2711941752u, 1);   // dt1_21_detail: the site's torn netting and weeds, left in front of the lobby
    for (const MhcHide &h : MHC_HIDE) {
        uint32_t m = h.name ? Joaat(h.name) : h.hash;
        N(N_CREATE_MODEL_HIDE, h.x, h.y, h.z, 2.5f, m, 1);
        n++;
    }
    Log("mile high club: %d construction models hidden", n);
}
// ---------------------------------------------------------------- Test commands (GoriOnline.cmd next to the .asi, one command per line)
static int g_lastCmd = 0;
static void ApplyOnlineMap(bool force);
static int g_testCam = 0;
static std::vector<int> *g_testObjs = nullptr;
static int g_testFps = 0;   // "fpscap 30": test sessions only, the console runs cooler (the game's thread waits here)
static void CommandTick() {
    if (g_testFps > 0) {
        static LARGE_INTEGER last{}, freq{};
        if (!freq.QuadPart) QueryPerformanceFrequency(&freq);
        LARGE_INTEGER t; QueryPerformanceCounter(&t);
        double left = 1000.0 / g_testFps - (t.QuadPart - last.QuadPart) * 1000.0 / freq.QuadPart;
        if (left > 1.0 && left < 200.0) Sleep((DWORD)left);
        QueryPerformanceCounter(&last);
    }
    if (Now() - g_lastCmd < 1000) return;
    g_lastCmd = Now();
    std::string path = g_dir + "GoriOnline.cmd";
    FILE *f = std::fopen(path.c_str(), "r");
    if (!f) return;
    std::vector<std::string> lines; char buf[512];
    while (std::fgets(buf, sizeof buf, f)) { std::string l(buf); while (!l.empty() && (l.back() == '\n' || l.back() == '\r')) l.pop_back(); if (!l.empty()) lines.push_back(l); }
    std::fclose(f);
    std::remove(path.c_str());
    for (auto &l : lines) {
        Log("cmd: %s", l.c_str());
        auto a = Split(l, ' ');
        std::string rest = l.size() > a[0].size() ? l.substr(a[0].size() + 1) : "";
        auto F = [&](size_t i) { return i < a.size() ? (float)std::atof(a[i].c_str()) : 0.f; };
        if (BoutiqueDebugCommand(a) || SfDebugCommand(a) || FeDebugCommand(a)) {}
        else if (a[0] == "bars" && a.size() > 1) EoBars((int)F(1));   // the radar's bars: 1 story, 2 Online
        else if (a[0] == "peek" && a.size() > 2) {   // peek <offset in the exe> <dwords>
            auto *at = (uint32_t *)((uint8_t *)GetModuleHandleA(nullptr) + std::strtoull(a[1].c_str(), nullptr, 16));
            std::string o; char b[16];
            for (int k = 0; k < (int)F(2) && k < 40; ++k) { std::snprintf(b, sizeof b, " %x", at[k]); o += b; }
            Log("peek %s:%s", a[1].c_str(), o.c_str());
        }
        else if (a[0] == "nat" && a.size() > 1) {   // any native by its hash: ints, floats (with a dot) and "strings"
            shv_nativeInit(std::strtoull(a[1].c_str(), nullptr, 16));
            static std::string keep[12];
            for (size_t k = 2; k < a.size() && k < 14; ++k) {
                if (a[k][0] == '"') { keep[k - 2] = a[k].substr(1); shv_nativePush64((uint64_t)keep[k - 2].c_str()); }
                else if (a[k].find('.') != std::string::npos) { float v = std::strtof(a[k].c_str(), nullptr); uint64_t u = 0; memcpy(&u, &v, 4); shv_nativePush64(u); }
                else shv_nativePush64((uint64_t)std::strtoll(a[k].c_str(), nullptr, 0));
            }
            uint64_t *r = shv_nativeCall(); Log("nat %s = %lld (%f)", a[1].c_str(), r ? (long long)*r : 0, r ? *(float *)r : 0.f);
        }
        else if (a[0] == "tp") Teleport(F(1), F(2), F(3), F(4));
        else if (a[0] == "islinfo") IslandLifeInfo();
        else if (a[0] == "gaprobe") GaProbe();
        else if (a[0] == "gabones") GaBones(a);
        else if (a[0] == "gafit" && a.size() > 2) GaFitShow((int)F(1), (int)F(2), a.size() > 3 ? F(3) : 0.f);
        else if (a[0] == "gacheck") GaCheck();
        else if (a[0] == "poolgap") PoolGap();
        else if (a[0] == "kick") KickTest();
        else if (a[0] == "seattest") SeatTest();
        else if (a[0] == "gatune" && a.size() > 2) {      // live numbers: gatune <what> <value>
            if (a[1] == "fireup") g_fireUp = F(2); else if (a[1] == "firek") g_fireK = F(2); else if (a[1] == "bathup") g_bathUp = F(2); else if (a[1] == "bathfwd") g_bathFwd = F(2); else if (a[1] == "bathturn") g_bathTurn = F(2);
            else if (a[1] == "smoke") { g_smokeK = F(2); if (a.size() > 3) g_smokeUp = F(3); LavaFxStop(); g_lavaFxT = 0; } else if (a[1] == "gymup") g_gymUp = F(2); else if (a[1] == "gymfwd") g_gymFwd = F(2); else if (a[1] == "gymturn") g_gymTurn = F(2);
            else if (a[1] == "bedup") g_bedUp = F(2); else if (a[1] == "bedalong") g_bedAlong = F(2); else if (a[1] == "sit" && a.size() > 3) g_sitUp[(int)F(2) % 7] = F(3);
        }
        else if (a[0] == "fmodel") { uint32_t m = Joaat(a.size() > 1 && a[1] == "f" ? "mp_f_freemode_01" : "mp_m_freemode_01"); if (LoadModel(m)) { N<int>(0x00A1CADD00108836ULL, N<int>(N_PLAYER_ID), m); N<int>(0x45EEE61580806D63ULL, Me()); } }      // tests: an Online body
        else if (a[0] == "gause" && a.size() > 1) GaUse(a[1][0], (int)F(2));
        else if (a[0] == "pc") ComputerCommand((int)F(1));
        else if (a[0] == "pcgo") ComputerGo(rest);
        else if (a[0] == "pcinfo") ComputerInfo();
        else if (a[0] == "pcev" && a.size() > 1) BrSend((unsigned)F(1), (int)F(2), (int)F(3), (int)F(4), (int)F(5));
        else if (a[0] == "harbour") HarbourInfo();
        else if (a[0] == "poolshot") { if (g_ga.i >= 0 && GACTS[g_ga.i].kind == 'X') { g_pg.aim += F(1); PgShoot(g_pg.aim, F(2)); } }
        else if (a[0] == "tapkey" && a.size() > 1) { N(N_SET_CONTROL_VALUE_NEXT_FRAME, 0, (int)F(1), 1.f); }
        else if (a[0] == "islpools") {   // drops you into every pool of the island: does one swim there? (tests)
            Vec3 was = Pos(Me()); int ok = 0, n = ISL_CNT(ISLAND_POOLS), i = 0;
            for (const float *q : ISLAND_POOLS) { N(N_SET_ENTITY_COORDS, Me(), q[0] + q[2] * 0.4f, q[1], q[5] + 1.f, 0, 0, 0, 0); Wait(i ? 2600 : 6000); Vec3 p = Pos(Me()); bool in = NB(N<int>(N_IS_ENTITY_IN_WATER, Me())), sw = NB(N<int>(N_IS_PED_SWIMMING, Me())); ok += q[6] < 1.2f ? in : sw; Log("pool %d at %.0f %.0f depth %.1f: in water %d swimming %d, %.2f m from the surface", i++, q[0], q[1], q[6], in, sw, p.z - q[5]); }
            N(N_SET_ENTITY_COORDS, Me(), was.x, was.y, was.z - 1.f, 0, 0, 0, 0); Log("pools: %d of %d fine", ok, n);
        }
        else if (a[0] == "fxat" && a.size() > 6) {   // fxat <asset> <effect> <x> <y> <z> <scale>: a looped effect there, seen from afar (tests); fxat - - 0 0 0 0 ends it
            static int fxa = 0; if (fxa) N(N_STOP_PARTICLE_FX_LOOPED, fxa, 0); fxa = 0;
            if (a[1] != "-") { N(N_REQUEST_NAMED_PTFX_ASSET, a[1].c_str()); for (int k = 0; k < 60 && !NB(N<int>(N_HAS_NAMED_PTFX_ASSET_LOADED, a[1].c_str())); ++k) Wait(20); N(N_USE_PARTICLE_FX_ASSET, a[1].c_str()); fxa = N<int>(N_START_PARTICLE_FX_LOOPED_AT_COORD, a[2].c_str(), F(3), F(4), F(5), 0.f, 0.f, 0.f, F(6), 0, 0, 0, 0); if (fxa) N(N_SET_PARTICLE_FX_LOOPED_FAR_CLIP_DIST, fxa, 2500.f); Log("fxat %s/%s: %d", a[1].c_str(), a[2].c_str(), fxa); }
        }
        else if (a[0] == "islfly" && a.size() > 1) { if (g_islFl.state) FlightEnd(); g_islTestPlane = a[1]; g_islFl.next = 0; }
        else if (a[0] == "islife" && a.size() > 1) { g_optIsland = a[1] != "0"; Log("island life %s", g_optIsland ? "on" : "off"); }      // tests: what it costs
        else if (a[0] == "island") IslandArrive(ISLAND_SPAWN[0], ISLAND_SPAWN[1], ISLAND_SPAWN[2], ISLAND_SPAWN[3]);
        else if (a[0] == "propinfo") BuzzPropInfo(rest);
        else if (a[0] == "enter") { int i = FindProp(rest); if (i >= 0) EnterProperty(i); }
        else if (a[0] == "webtest") {   // webtest <WWW_SITE> [seconds]: the game's own web browser movie
            std::string site = a.size() > 1 ? a[1] : "WWW_EYEFIND_INFO";
            int secs = a.size() > 2 ? std::atoi(a[2].c_str()) : 12;
            int mv = N<int>(N_REQUEST_SCALEFORM_MOVIE, "web_browser");
            int t0 = Now();
            while (!NB(N<int>(N_HAS_SCALEFORM_MOVIE_LOADED, mv)) && Now() - t0 < 6000) Wait(0);
            Log("webtest: movie %d loaded %d", mv, N<int>(N_HAS_SCALEFORM_MOVIE_LOADED, mv));
            N(N_BEGIN_SCALEFORM_MOVIE_METHOD, mv, "GO_TO_WEBPAGE");
            N(N_BEGIN_TEXT_COMMAND_SCALEFORM_STRING, "STRING");
            N(N_ADD_TEXT_COMPONENT_SUBSTRING_WEBSITE, site.c_str());
            N(N_END_TEXT_COMMAND_SCALEFORM_STRING);
            N(N_END_SCALEFORM_MOVIE_METHOD);
            // appinternet.ysc: wait for the site's movie, INITIALISE_WEBSITE, IS_SITE_DYNAMIC
            t0 = Now();
            while (!NB(N<int>(N_HAS_SCALEFORM_CONTAINER_MOVIE_LOADED_INTO_PARENT, mv)) && Now() - t0 < 8000) { N(N_DRAW_SCALEFORM_MOVIE_FULLSCREEN, mv, 255, 255, 255, 255, 0); Wait(0); }
            N(N_BEGIN_SCALEFORM_MOVIE_METHOD, mv, "INITIALISE_WEBSITE");
            N(N_END_SCALEFORM_MOVIE_METHOD);
            N(N_BEGIN_SCALEFORM_MOVIE_METHOD, mv, "IS_SITE_DYNAMIC");
            int rv = N<int>(N_END_SCALEFORM_MOVIE_METHOD_RETURN_VALUE);
            t0 = Now();
            while (!NB(N<int>(N_IS_SCALEFORM_MOVIE_METHOD_RETURN_VALUE_READY, rv)) && Now() - t0 < 3000) { N(N_DRAW_SCALEFORM_MOVIE_FULLSCREEN, mv, 255, 255, 255, 255, 0); Wait(0); }
            Log("webtest %s: container loaded %d, dynamic %d, website %d page %d", site.c_str(), N<int>(N_HAS_SCALEFORM_CONTAINER_MOVIE_LOADED_INTO_PARENT, mv),
                N<int>(N_GET_SCALEFORM_MOVIE_METHOD_RETURN_VALUE_INT, rv), N<int>(N_GET_CURRENT_WEBSITE_ID), N<int>(N_GET_CURRENT_WEBPAGE_ID));
            int until = Now() + secs * 1000, logged = 0;
            while (Now() < until) {
                N(N_DISABLE_ALL_CONTROL_ACTIONS, 0);
                N(N_HIDE_HUD_AND_RADAR_THIS_FRAME);
                N(N_BEGIN_SCALEFORM_MOVIE_METHOD, mv, "SET_MOUSE_INPUT");
                N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_FLOAT, N<float>(N_GET_DISABLED_CONTROL_NORMAL, 2, 239));
                N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_FLOAT, N<float>(N_GET_DISABLED_CONTROL_NORMAL, 2, 240));
                N(N_END_SCALEFORM_MOVIE_METHOD);
                N(N_DRAW_SCALEFORM_MOVIE_FULLSCREEN, mv, 255, 255, 255, 255, 0);
                if (NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 2, 237)) || NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 2, 201))) {   // click
                    N(N_BEGIN_SCALEFORM_MOVIE_METHOD, mv, "SET_INPUT_EVENT");
                    N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_FLOAT, 16.f);
                    N(N_END_SCALEFORM_MOVIE_METHOD);
                    N(N_BEGIN_SCALEFORM_MOVIE_METHOD, mv, "GET_CURRENT_SELECTION");
                    int sel = N<int>(N_END_SCALEFORM_MOVIE_METHOD_RETURN_VALUE);
                    for (int w = 0; w < 30 && !NB(N<int>(N_IS_SCALEFORM_MOVIE_METHOD_RETURN_VALUE_READY, sel)); ++w) Wait(0);
                    Log("webtest click: selection %d website %d page %d", N<int>(N_GET_SCALEFORM_MOVIE_METHOD_RETURN_VALUE_INT, sel), N<int>(N_GET_CURRENT_WEBSITE_ID), N<int>(N_GET_CURRENT_WEBPAGE_ID));
                }
                if (Now() - logged > 3000) { logged = Now(); Log("webtest: website %d page %d", N<int>(N_GET_CURRENT_WEBSITE_ID), N<int>(N_GET_CURRENT_WEBPAGE_ID)); }
                Wait(0);
            }
            N(N_SET_SCALEFORM_MOVIE_AS_NO_LONGER_NEEDED, &mv);
        }
        else if (a[0] == "rank") { RankBarShow(g_rp, g_rp, 5000); Log("rank: rp %d level %d (%d..%d), movie loaded %d", g_rp, LevelOf(g_rp), RpFor(LevelOf(g_rp)), RpFor(LevelOf(g_rp) + 1), N<int>(N_HAS_SCALEFORM_SCRIPT_HUD_MOVIE_LOADED, 19)); }
        else if (a[0] == "custdel" && !rest.empty()) { Log("custdel %s: %d", rest.c_str(), (int)g_cust.erase(rest)); Save(); }   // a saved value (a test's race record...)
        else if (a[0] == "giverp") { GiveRP(std::atoi(rest.c_str()), "test"); }
        else if (a[0] == "delprop") {   // undo a test purchase: ownership, its garage cars, its business state
            int n0 = (int)g_props.size(), c0 = (int)g_garage.size();
            g_props.erase(std::remove(g_props.begin(), g_props.end(), rest), g_props.end());
            g_garage.erase(std::remove_if(g_garage.begin(), g_garage.end(), [&](const GVeh &g) { return g.prop == rest; }), g_garage.end());
            g_biz.erase(std::remove_if(g_biz.begin(), g_biz.end(), [&](const BizState &b) { return b.prop == rest; }), g_biz.end());
            if (g_spawnProp == rest) g_spawnProp.clear();
            g_personalIdx = -1;
            Save(); RefreshPropertyBlips();
            Log("delprop %s: %d property, %d vehicles removed", rest.c_str(), n0 - (int)g_props.size(), c0 - (int)g_garage.size());
        }
        else if (a[0] == "delspv") {   // delspv <MOC|Avenger|Terrorbyte|Kosatka>: undo a test purchase of a special vehicle's configuration
            for (int k = 0; k < SPV_COUNT; ++k) if (rest == SPV[k].key) { SpvForget(k); g_cust.erase(SpvKey(k)); }
            if (rest == "Ballistic") { if (g_bal.on) BallisticOff(false); g_cust.erase(BAL_OWNED); }
            Save(); Log("delspv %s", rest.c_str());
        }
        else if (a[0] == "quitact") QuitActivity();   // quitact: Quit Job, whatever it is (test)
        else if (a[0] == "quitjob") { if (g_mActive) FailMission("Quit (test)"); }
        else if (a[0] == "testjob") {   // 3 walk-to points east of the player: a co-op job worth $5,000 to each member
            Vec3 p = Pos(Me());
            Mission m; m.name = "CO-OP TEST"; m.coopPay = 5000;
            for (int i = 1; i <= 3; ++i) m.steps.push_back(Goto("Go to ~y~point " + std::to_string(i) + "~s~.", V3(p.x + 12.f * i, p.y, p.z), 3.f));
            m.onSuccess = [] { Shard("~g~CO-OP TEST PASSED", ""); };
            StartMission(m);
        }
        else if (a[0] == "jobs") {   // log the co-op job list and our job state
            Log("jobs: api %d you %d hosting %d | %d open", LO().getJobs ? 1 : 0, (int)YouActive(), (int)g_coopHosting, (int)g_coopJobs.size());
            for (const CoopJob &j : g_coopJobs) Log("  job %u \"%s\" host %s members %d status %d", j.id, j.title.c_str(), j.host.c_str(), j.members, j.status);
            Log("  state: id %u host %s status %d step %d obj %.0f %.0f %.0f payout %d text \"%s\" members %s blip %d",
                g_coop.id, g_coop.host.c_str(), g_coop.status, g_coop.step, g_coop.obj.x, g_coop.obj.y, g_coop.obj.z, g_coop.payout, g_coop.text.c_str(), g_coop.members.c_str(), g_coopBlip);
        }
        else if (a[0] == "label") { for (size_t k = 1; k < a.size(); ++k) Log("label %s = \"%s\"", a[k].c_str(), Label(a[k].c_str()).c_str()); }
        else if (a[0] == "avtest") {   // the Avenger 350 m up with us at the controls, then the autopilot
            int v = g_spvVeh[SPV_AVENGER];
            if (!Exists(v)) { SpvRequest(SPV_AVENGER); v = g_spvVeh[SPV_AVENGER]; }
            if (Exists(v)) {
                Vec3 p = Pos(Me());
                N(N_SET_ENTITY_COORDS, v, p.x, p.y, p.z + 350.f, 0, 0, 0, 0);
                N(N_SET_ENTITY_HEADING, v, 90.f);
                N(N_SET_PED_INTO_VEHICLE, Me(), v, -1);
                N(N_SET_VEHICLE_ENGINE_ON, v, 1, 1, 0);
                N(N_CONTROL_LANDING_GEAR, v, 3);
                N(N_SET_VEHICLE_FORWARD_SPEED, v, 50.f);
                Wait(1500);
                AvengerAutopilot();
            }
            Log("avtest: avenger %d flying %d pilot %d in %d", v, (int)AvengerFlying(), g_avPilot, g_spvIn);
        }
        else if (a[0] == "avstat") {
            int v = g_spvVeh[SPV_AVENGER];
            Vec3 vp = Exists(v) ? Pos(v) : V3(0, 0, 0);
            Log("avstat: avenger %d at %.0f %.0f %.0f speed %.1f agl %.0f pilot %d alive %d | me in spv %d, vehicle %d, at %.0f %.0f %.0f", v, vp.x, vp.y, vp.z,
                Exists(v) ? N<float>(N_GET_ENTITY_SPEED, v) : 0.f, Exists(v) ? N<float>(N_GET_ENTITY_HEIGHT_ABOVE_GROUND, v) : 0.f, g_avPilot,
                Exists(g_avPilot) ? (int)!Dead(g_avPilot) : 0, g_spvIn, MyVehicle(), Pos(Me()).x, Pos(Me()).y, Pos(Me()).z);
        }
        else if (a[0] == "avctl") AvengerTakeControls();
        else if (a[0] == "ammu") { g_menuOpen = true; g_stack.clear(); Open((MenuId)SH_AMMU); }   // the Ammu-Nation menu anywhere (test)
        else if (a[0] == "lsc") { if (InAnyVehicle()) MsEnter(std::max(0, std::min(NMS_SHOPS - 1, a.size() > 1 ? std::atoi(a[1].c_str()) : 2))); }   // lsc [shop]: a mod shop on the current vehicle (test)
        else if (a[0] == "shops") {
            Log("shops: near LSC %d, near Ammu-Nation %d, in vehicle %d (personal %d), lsc %d, armour %d", NearShop(LSC_SPOTS, 6, 9.f), NearShop(AMMU_SPOTS, 11, 3.f),
                MyVehicle(), (int)(MyVehicle() == g_personal), g_lscAt, N<int>(N_GET_PED_ARMOUR, Me()));
        }
        else if (a[0] == "races") {   // log the installed races
            g_raceListAt = -100000; RefreshRaceList();
            for (auto &d : g_raceList) Log("race %s: \"%s\" %d cps, %d grid, %d vehicles, laps %d", d.file.c_str(), d.name.c_str(), (int)d.cps.size(), (int)d.grid.size(), (int)d.vehicles.size(), (int)d.laps);
            Log("races: %d installed; current phase %d cp %d/%d", (int)g_raceList.size(), g_race.phase, g_race.cp, g_race.total);
        }
        else if (a[0] == "hbtune" && a.size() > 4) { g_hbRot = F(1); g_hbAhead = F(2); g_hbUp = F(3); g_hbW = F(4); g_hbMode = (int)F(5); g_hbRotX = F(6); g_hbCorner = (int)F(7); Log("hbtune %.0f %.2f %.2f %.2f", g_hbRot, g_hbAhead, g_hbUp, g_hbW); }   // the heist board's placement (test)
        else if (a[0] == "hbprop" && a.size() > 3) { g_hbPropAhead = F(1); g_hbPropZ = F(2); g_hbPropRot = F(3); if (g_hb.prop) DeleteEntity(g_hb.prop); }   // the board prop's placement (test)
        else if (a[0] == "hbmap" && a.size() > 10) {   // hbmap on first solid ahead rx ry rz side up scale: the heist map's drawing (test)
            g_hbMapOn = (int)F(1); g_hbMapFirst = (int)F(2); g_hbMapSolid = (int)F(3); g_hbMapAhead = F(4); g_hbMapRX = F(5); g_hbMapRY = F(6); g_hbMapRZ = F(7);
            g_hbMapSide = F(8); g_hbMapUp = F(9); g_hbMapScale = F(10);
        }
        else if (a[0] == "hgame" && a.size() > 1) {   // hgame drill [auto] | hack | ret <n> | stop: a heist minigame here (test)
            g_hgAuto = a.size() > 2 && a[2] == "auto";
            if (a[1] == "drill") { DrillStart(); g_hgTest = 1; } else if (a[1] == "hack") { HackStart(); g_hgTest = 2; }
            else if (a[1] == "ret" && a.size() > 2) g_hack.inject = std::atoi(a[2].c_str());
            else if (a[1] == "bg" && a.size() > 2) g_hack.background = std::atoi(a[2].c_str());
            else { if (g_drill.on) DrillEnd(); if (g_hack.on) HackEnd(); g_hgTest = 0; }
        }
        else if (a[0] == "menuat" && a.size() > 1) OpenMenuAt((MenuId)std::atoi(a[1].c_str()));   // menuat <id>: that menu (test)
        else if (a[0] == "menuoff") { CloseMenu(); }
        else if (a[0] == "menuwardrobe") { g_menuOpen = true; g_stack.clear(); Open((MenuId)AM_WARDROBE); }   // the wardrobe menu anywhere (test)
        else if (a[0] == "cminvite" && a.size() > 1) ContactRequestJob(std::atoi(a[1].c_str()) % NCONTACTS);   // cminvite <contact>: the job invite (test)
        else if (a[0] == "hbtest" && a.size() > 1) {   // hbtest <heist>: to the board's spot and on the board, inside an apartment (test)
            g_hb.heist = std::atoi(a[1].c_str()) % NHEISTS;
            Vec3 sp; float sh;
            if (HbSpot(sp, sh)) { N(N_SET_ENTITY_COORDS_NO_OFFSET, Me(), sp.x, sp.y, sp.z + 1.f, 0, 0, 0); N(N_SET_ENTITY_HEADING, Me(), sh); Log("hbtest: spot %.2f %.2f %.2f h %.1f", sp.x, sp.y, sp.z, sh); Wait(1500); }
            HbOpen();
        }
        else if (a[0] == "hboff") HbClose();
        else if (a[0] == "hbside" && a.size() > 2) { g_hbSide = F(1); g_hbMapSide = F(2); }   // hbside <movie> <map>: their sideways offsets, + to your left (test)
        else if (a[0] == "hbfake" && a.size() > 1) {   // hbfake <heist|-1> [crew,names]: that heist's finale board with that crew, nothing saved (test)
            g_hbFakeHeist = std::atoi(a[1].c_str()); g_hbFakeCrew = a.size() > 2 ? a[2] : "";
            for (int s2 = 0; s2 < 4; ++s2) Log("hbfake: %d slot %d %s", g_hbFakeHeist, s2, HbRole(g_hbFakeHeist, s2));
        }
        else if (a[0] == "hbslot" && a.size() > 3) {   // hbslot <dict|-> <done> <open>: how the slots are filled (test)
            g_hbTex = a[1] == "-" ? "" : a[1]; g_hbDone = std::atoi(a[2].c_str()); g_hbOpen = std::atoi(a[3].c_str()); g_hb.builtStage = -1;
            if (!g_hbTex.empty()) N(N_REQUEST_STREAMED_TEXTURE_DICT, g_hbTex.c_str(), 0);
        }
        else if (a[0] == "roomscan") {   // roomscan: the rooms around you, each with its extent, in the log (test: finds a property's planning room)
            int me = Me(); Vec3 c = Pos(me);
            N(N_FREEZE_ENTITY_POSITION, me, 1);
            struct Box { int n; float x0, x1, y0, y1, z0, z1; };
            std::map<uint32_t, Box> rooms;
            std::vector<float> levels = {0.f, 3.5f, -3.5f, -7.f, -10.5f, 7.f, 10.5f, 14.f};
            if (a.size() > 1) { levels.clear(); for (size_t i = 1; i < a.size(); ++i) levels.push_back(F(i)); }   // roomscan [dz...]: the heights to look at
            for (float dz : levels) for (float dx = -30.f; dx <= 30.f; dx += 2.f) for (float dy = -30.f; dy <= 30.f; dy += 2.f) {
                float x = c.x + dx, y = c.y + dy, z = c.z + dz;
                N(N_SET_ENTITY_COORDS_NO_OFFSET, me, x, y, z, 0, 0, 0);
                Wait(0);
                uint32_t k = N<uint32_t>(N_GET_ROOM_KEY_FROM_ENTITY, me);
                if (!k) continue;
                auto it = rooms.find(k);
                if (it == rooms.end()) rooms[k] = {1, x, x, y, y, z, z};
                else { Box &b = it->second; ++b.n; b.x0 = std::min(b.x0, x); b.x1 = std::max(b.x1, x); b.y0 = std::min(b.y0, y); b.y1 = std::max(b.y1, y); b.z0 = std::min(b.z0, z); b.z1 = std::max(b.z1, z); }
            }
            N(N_SET_ENTITY_COORDS_NO_OFFSET, me, c.x, c.y, c.z, 0, 0, 0);
            N(N_FREEZE_ENTITY_POSITION, me, 0);
            Log("roomscan %s: at %.2f %.2f %.2f, %d rooms, planning %08x, study %08x, stilts a %08x, stilts b %08x", g_inside >= 0 ? PROPS[g_inside].name : "-", c.x, c.y, c.z, (int)rooms.size(), Joaat("rm_high_planning"), Joaat("mp_apt_h_01_study"), Joaat("mr_mp_stilts_a_plan"), Joaat("mr_mp_stilts_b_PlanRm"));
            for (auto &kv : rooms) Log("roomscan   %08x n %d x %.0f..%.0f y %.0f..%.0f z %.1f..%.1f", kv.first, kv.second.n, kv.second.x0, kv.second.x1, kv.second.y0, kv.second.y1, kv.second.z0, kv.second.z1);
        }
        else if (a[0] == "ray" && a.size() > 4) {   // ray x y z heading: what's ahead, in the log (test: measures walls)
            float x = F(1), y = F(2), z = F(3), r = F(4) * 3.14159f / 180.f;
            int t = N<int>(N_START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE, x, y, z, x - std::sin(r) * 30.f, y + std::cos(r) * 30.f, z, 1 | 16, Me(), 7);
            int hit = 0, ent = 0; Vec3 e{}, n{};
            N<int>(N_GET_SHAPE_TEST_RESULT, t, &hit, &e, &n, &ent);
            Log("ray from %.2f %.2f %.2f h %.0f: hit %d at %.2f %.2f %.2f (%.2f m)", x, y, z, F(4), hit, e.x, e.y, e.z, hit ? Dist(e, V3(x, y, z)) : -1.f);
        }
        else if (a[0] == "hbcheck") {   // hbcheck: this apartment's planning spot: the room there, the wall ahead, in the log (test)
            Vec3 p; float h;
            if (!HbSpot(p, h)) Log("hbcheck %s: no spot", g_inside >= 0 ? PROPS[g_inside].name : "-");
            else {
                N(N_SET_ENTITY_COORDS_NO_OFFSET, Me(), p.x, p.y, p.z + 1.f, 0, 0, 0);
                Wait(500);
                uint32_t room = N<uint32_t>(N_GET_ROOM_KEY_FROM_ENTITY, Me());
                float r = h * 3.14159f / 180.f;
                auto probe = [&](float x2, float y2, float z2, float z1) {   // the map only: the board itself must not count as the wall
                    int t = N<int>(N_START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE, p.x, p.y, z1, x2, y2, z2, 1, Me(), 7);
                    int hit = 0, ent = 0; Vec3 e{}, n{};
                    N<int>(N_GET_SHAPE_TEST_RESULT, t, &hit, &e, &n, &ent);
                    return hit ? Dist(e, V3(p.x, p.y, z1)) : -1.f;
                };
                float wall = probe(p.x - std::sin(r) * 10.f, p.y + std::cos(r) * 10.f, p.z + 1.7f, p.z + 1.7f);
                float back = probe(p.x + std::sin(r) * 10.f, p.y - std::cos(r) * 10.f, p.z + 1.7f, p.z + 1.7f);
                float floorAt = probe(p.x, p.y, p.z - 5.f, p.z + 1.5f);
                Log("hbcheck %s: spot %.2f %.2f %.2f h %.0f, %s %08x, wall %.2f m, behind %.2f m, floor %.2f m below the spot's feet", PROPS[g_inside].name, p.x, p.y, p.z, h, room == Joaat("rm_high_planning") ? "PLANNING" : "other", room, wall, back, floorAt - 1.5f);
            }
        }
        else if (a[0] == "hbfind") {   // hbfind [heading]: this property's planning room and its board's spot, in the log (test)
            int me = Me(); Vec3 c = Pos(me);
            const InteriorDef *d = g_inside >= 0 ? PropInterior(g_inside) : nullptr;
            float wallH = a.size() > 1 ? F(1) : d ? d->h : 0.f;
            N(N_FREEZE_ENTITY_POSITION, me, 1);
            float sx = 0.f, sy = 0.f, sz = 0.f; int n = 0; uint32_t which = 0;
            for (float dz : {0.f, 3.5f, -3.5f, -7.f, -10.5f}) for (float dx = -30.f; dx <= 30.f; dx += 2.f) for (float dy = -30.f; dy <= 30.f; dy += 2.f) {
                float x = c.x + dx, y = c.y + dy, z = c.z + dz;
                N(N_SET_ENTITY_COORDS_NO_OFFSET, me, x, y, z, 0, 0, 0);
                Wait(0);
                uint32_t k = N<uint32_t>(N_GET_ROOM_KEY_FROM_ENTITY, me);
                if (k == Joaat("rm_high_planning") || k == Joaat("mr_mp_stilts_a_plan") || k == Joaat("mr_mp_stilts_b_PlanRm")) { sx += x; sy += y; sz += z; ++n; which = k; }
            }
            if (!n) Log("hbfind %s: no planning room", g_inside >= 0 ? PROPS[g_inside].name : "-");
            else {
                Vec3 m = V3(sx / n, sy / n, sz / n);
                auto probe = [&](Vec3 from, float hd) {
                    float r = hd * 3.14159f / 180.f;
                    int t = N<int>(N_START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE, from.x, from.y, from.z, from.x - std::sin(r) * 15.f, from.y + std::cos(r) * 15.f, from.z, 1, me, 7);
                    int hit = 0, ent = 0; Vec3 e{}, nn{};
                    N<int>(N_GET_SHAPE_TEST_RESULT, t, &hit, &e, &nn, &ent);
                    return hit ? Dist(e, from) : -1.f;
                };
                N(N_SET_ENTITY_COORDS_NO_OFFSET, me, m.x, m.y, m.z, 0, 0, 0);
                Wait(300);
                int ft = N<int>(N_START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE, m.x, m.y, m.z, m.x, m.y, m.z - 6.f, 1, me, 7);
                int fh = 0, fe = 0; Vec3 fp{}, fn{};
                N<int>(N_GET_SHAPE_TEST_RESULT, ft, &fh, &fp, &fn, &fe);
                float floorZ = fh ? fp.z : m.z - 1.f;
                Vec3 eye = V3(m.x, m.y, floorZ + 1.1f);
                float ahead = probe(eye, wallH), left = probe(eye, wallH + 90.f), right = probe(eye, wallH - 90.f);
                float r = wallH * 3.14159f / 180.f, fx = -std::sin(r), fy = std::cos(r), lx = -std::cos(r), ly = -std::sin(r);
                float shift = (left - right) / 2.f;
                Vec3 spot = V3(m.x + fx * (ahead - 0.56f) + lx * shift, m.y + fy * (ahead - 0.56f) + ly * shift, floorZ);
                Log("hbfind %s (%s): {%.2ff, %.2ff, %.2ff, %.1ff} room %s, wall ahead %.2f, left %.2f, right %.2f", PROPS[g_inside].name, d ? d->id : "-", spot.x, spot.y, spot.z, wallH, which == Joaat("rm_high_planning") ? "high" : which == Joaat("mr_mp_stilts_a_plan") ? "stilts a" : "stilts b", ahead, left, right);
            }
            N(N_SET_ENTITY_COORDS_NO_OFFSET, me, c.x, c.y, c.z, 0, 0, 0);
            N(N_FREEZE_ENTITY_POSITION, me, 0);
        }
        else if (a[0] == "heistcel" && a.size() > 1) {   // heistcel h [elite 0/1] [awards 0/1]: a finale's end screen, nothing paid (test)
            int h = std::atoi(a[1].c_str()) % NHEISTS; bool ok = a.size() < 3 || a[2] != "0", aw = a.size() > 3 && a[3] == "1";
            int cut = HEISTS[h].payout * 55 / 100;
            int e = h < 5 ? (ok ? 60000 : 900000) : 0;
            EliteLines(h, cut, 55, e, e, ok ? 0.f : 40.f, ok ? 0.f : 40.f, ok ? 80 : 10, !ok, aw, aw, aw, aw);
            JobCelebrate(HEISTS[h].name, 0, true, 0, g_rp, HEISTS[h].rp, 0, "");
        }
        else if (a[0] == "hbaward") {    // hbaward [clear]: the one-time bonuses' state (test)
            if (a.size() > 1 && a[1] == "clear") { g_ha.first = g_ha.next = 0; g_ha.broken = g_ha.dead = g_ha.crewBroken = g_ha.crewSet = false; g_ha.crew.clear(); g_heistCuts = 0; g_heistCutsX = 0; Save(); }
            Log("hbaward: first %d next %d broken %d dead %d crewBroken %d crewSet %d crew %s", g_ha.first, g_ha.next, (int)g_ha.broken, (int)g_ha.dead, (int)g_ha.crewBroken, (int)g_ha.crewSet, g_ha.crew.c_str());
        }
        else if (a[0] == "hbrays") {   // hbrays: from here, the interior's heading and the walls all around, in the log (test)
            int me = Me(); Vec3 c = Pos(me);
            int in = N<int>(N_GET_INTERIOR_FROM_ENTITY, me);
            uint32_t k = N<uint32_t>(N_GET_ROOM_KEY_FROM_ENTITY, me);
            std::string line;
            for (int d = 0; d < 360; d += 10) {
                float r = d * 3.14159f / 180.f;
                int t = N<int>(N_START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE, c.x, c.y, c.z, c.x - std::sin(r) * 15.f, c.y + std::cos(r) * 15.f, c.z, 1, me, 7);
                int hit = 0, ent = 0; Vec3 e{}, nn{};
                N<int>(N_GET_SHAPE_TEST_RESULT, t, &hit, &e, &nn, &ent);
                char b[24]; std::snprintf(b, sizeof b, "%.2f ", hit ? Dist(e, c) : -1.f); line += b;
            }
            Log("hbrays %s at %.2f %.2f %.2f: interior %d heading %.1f room %08x rays %s", g_inside >= 0 ? PROPS[g_inside].name : "-", c.x, c.y, c.z, in, N<float>(N_GET_INTERIOR_HEADING, in), k, line.c_str());
        }
        else if (a[0] == "hbwall" && a.size() > 1) {   // hbwall h: from the middle of a room, the wall that way: its exact heading (by its normal) and a board's spot on it (test)
            int me = Me(); Vec3 c = Pos(me);
            auto ray = [&](Vec3 from, float hd, Vec3 *nrm) {
                float r = hd * 3.14159f / 180.f;
                int t = N<int>(N_START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE, from.x, from.y, from.z, from.x - std::sin(r) * 15.f, from.y + std::cos(r) * 15.f, from.z, 1, me, 7);
                int hit = 0, ent = 0; Vec3 e{}, nn{};
                N<int>(N_GET_SHAPE_TEST_RESULT, t, &hit, &e, &nn, &ent);
                if (nrm) *nrm = nn;
                return hit ? Dist(e, from) : -1.f;
            };
            Vec3 n{};
            float d0 = ray(c, F(1), &n);
            float w = std::atan2(n.x, -n.y) * 180.f / 3.14159f;
            if (w < 0.f) w += 360.f;
            float ahead = ray(c, w, nullptr), left = ray(c, w + 90.f, nullptr), right = ray(c, w - 90.f, nullptr);
            int ft = N<int>(N_START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE, c.x, c.y, c.z, c.x, c.y, c.z - 6.f, 1, me, 7);
            int fh = 0, fe = 0; Vec3 fp{}, fn{};
            N<int>(N_GET_SHAPE_TEST_RESULT, ft, &fh, &fp, &fn, &fe);
            float r = w * 3.14159f / 180.f, fx = -std::sin(r), fy = std::cos(r), lx = -std::cos(r), ly = -std::sin(r);
            float shift = (left - right) / 2.f;
            Log("hbwall %s (%s) toward %s: first hit %.2f; {%.2ff, %.2ff, %.2ff, %.1ff} ahead %.2f left %.2f right %.2f", g_inside >= 0 ? PROPS[g_inside].name : "-", g_inside >= 0 && PropInterior(g_inside) ? PropInterior(g_inside)->id : "-", a[1].c_str(), d0,
                c.x + fx * (ahead - 0.56f) + lx * shift, c.y + fy * (ahead - 0.56f) + ly * shift, fh ? fp.z : c.z - 1.1f, w, ahead, left, right);
        }
        else if (a[0] == "heistcor" && a.size() > 1) { g_heistTest = true; OpenHeistCorona(std::atoi(a[1].c_str()) % NHEISTS); g_heistTest = false; }   // heistcor h: a heist's lobby (test)
        else if (a[0] == "pedvis" && a.size() > 1) { N(N_SET_ENTITY_VISIBLE, Me(), a[1] != "0", 0); }   // pedvis 0|1: the character hidden for a photo (test)
        else if (a[0] == "die") { N(N_SET_ENTITY_INVINCIBLE, Me(), 0); N(N_SET_ENTITY_HEALTH, Me(), 0, 0, 0); }   // die: the character dies, to see the respawn (test)
        else if (a[0] == "mauto" && a.size() > 1) { g_mAuto = a[1] == "1"; Log("mauto %d", g_mAuto ? 1 : 0); }   // mauto 1|0: missions play themselves and end unpaid (test)
        else if (a[0] == "cutdbg") g_cutDebug = a.size() > 1 && a[1] == "0" ? 0 : 1;   // cutdbg [0]: log the roles while a heist scene plays (test)
        else if (a[0] == "corlobby" && a.size() > 1) { if (CoronaActive()) { g_cor.page = CRP_INVITE; g_cor.sel = 0; CoronaSetLobby(std::atoi(a[1].c_str())); Log("corlobby: job open %d", (int)g_cor.jobOpen); } }   // corlobby 1|0: the lobby open to the session (test)
        else if (a[0] == "hbready") { g_heistReadyAt = 0; Save(); Log("hbready: no cooldown"); }   // hbready: Lester's cooldown after a finale cleared (test)
        else if (a[0] == "cmcor" && a.size() > 2) { int c = std::atoi(a[1].c_str()) % NCONTACTS; OpenCorona(ContactCorona(c, std::min(std::atoi(a[2].c_str()), CONTACTS[c].count - 1))); }   // cmcor <contact> <mission>: its lobby (test)
        else if (a[0] == "corsel" && a.size() > 1) { if (CoronaActive()) { g_cor.sel = std::atoi(a[1].c_str()); Log("corsel: %d of %d", g_cor.sel, (int)g_corActs.size()); } }   // corsel n: the lobby's row n; corgo: Select; corback: Back (test)
        else if (a[0] == "jobphotos") { if (a.size() > 1 && a[1] == "stop") JpEnd(); else JobPhotosRun(a.size() > 1 ? a[1] : "all", a.size() > 2 ? std::atoi(a[2].c_str()) : 0); }
        else if (a[0] == "jobphoto" && a.size() > 1) { CoronaDef d; if (CoronaFromKey(rest, d)) { d.key = rest; JpBegin(); Log("jobphoto %s %s: %d", JobPhotoId(d).c_str(), d.title.c_str(), (int)JpScene(d)); } }
        else if (a[0] == "corkey" && a.size() > 1) { CoronaDef d; if (CoronaFromKey(rest, d)) OpenCorona(d); else Log("corkey: no activity for %s", rest.c_str()); }   // corkey c,0,3 | r,0,Bus Race.xml | s,1 | d,0 | a,0 | h,0,0: its lobby (test)
        else if (a[0] == "wjob" && a.size() > 1) { WorldJobsList(); int i = std::atoi(a[1].c_str()); if (i >= 0 && i < (int)g_wjobs.size()) { Log("wjob %d of %d: %s, %s", i, (int)g_wjobs.size(), g_wjobs[i].type.c_str(), g_wjobs[i].name.c_str()); Teleport(g_wjobs[i].at.x, g_wjobs[i].at.y - 7.f, g_wjobs[i].at.z, 0.f); } }   // wjob n: in front of a job's corona (test)
        else if (a[0] == "shard" && a.size() > 2) { auto dash = [](std::string t) { for (char &ch : t) if (ch == '_') ch = ' '; return t; }; Shard(dash(a[2]), a.size() > 3 ? dash(a[3]) : "", std::atoi(a[1].c_str()), 116); }   // shard <style 0-3> <title> <text> (_ for spaces; test)
        else if (a[0] == "slow") g_slowMs = a.size() > 1 ? std::clamp(std::atoi(a[1].c_str()), 0, 200) : 0;   // slow <ms>: sleeps that long every frame (long tests on the hot BC-250); slow: off
        else if (a[0] == "corgo") { if (CoronaActive()) CoronaSelect(); }
        else if (a[0] == "corback") { if (CoronaActive()) CoronaBack(); }
        else if (a[0] == "corplay") { if (CoronaActive()) CoronaPlay(); }   // corplay: the lobby's Play (test)
        else if (a[0] == "hbscenes" && a.size() > 1) g_heistScenes = a[1] == "1";   // hbscenes 0|1: the end scenes of heist jobs (test)
        else if (a[0] == "cutw" && a.size() > 1) PlayCut(a[1].c_str(), a.size() > 2 ? std::atoi(a[2].c_str()) : 4, true, true);   // cutw <name> [roles]: a heist scene where it was made (test)
        else if (a[0] == "cut" && a.size() > 1) PlayCut(a[1].c_str(), a.size() > 2 ? std::atoi(a[2].c_str()) : 4, true);   // cut <name> [roles]: a heist cutscene in the apartment you're in (test)
        else if (a[0] == "mgo") { if (g_mActive && g_mStep < g_m.steps.size()) { Vec3 v = g_m.steps[g_mStep].pos; N(N_SET_ENTITY_COORDS_NO_OFFSET, Me(), v.x, v.y, v.z + 1.f, 0, 0, 0); } }   // mgo: to the step's target (test)
        else if (a[0] == "mshoot") {   // mshoot: a real bullet of yours into every enemy alive, so that the kills count as yours (test)
            int n = 0;
            for (int p : g_mPeds) if (Exists(p) && !Dead(p)) {
                Vec3 t = Pos(p);
                N(N_SHOOT_SINGLE_BULLET_BETWEEN_COORDS_IGNORE_ENTITY, t.x, t.y, t.z + 1.2f, t.x, t.y, t.z + .6f, 500, 1, Joaat("weapon_heavysniper"), Me(), 0, 1, 2000.f, Me(), 0);
                ++n;
            }
            Log("mshoot: %d shot, kills so far %d", n, g_mKills);
        }
        else if (a[0] == "elitestat") {   // elitestat: what the Elite Challenge has counted so far (test)
            { int alive = 0; for (int p : g_mPeds) if (Exists(p) && !Dead(p)) ++alive;
              bool act = g_mActive && g_mStep < g_m.steps.size();
              Log("missionstat: active %d step %d/%d kill %d up %d alive %d ally %d veh %d", (int)g_mActive, (int)g_mStep, (int)g_m.steps.size(), act && g_m.steps[g_mStep].type == S_KILL ? 1 : 0, (int)g_enemiesUp, alive, g_mAlly, MyVehicle()); }
            Log("elitestat: on %d h %d time %d veh %d %.1f%% ally %d %.1f%% extract %d alarm %d noose %d kills %d wanted %d", (int)g_elite.on, g_elite.h, g_elite.on ? Now() - g_elite.startMs : 0, g_elite.veh, g_elite.vehDamage, g_elite.ally, g_elite.allyDamage, g_elite.allyStart ? Now() - g_elite.allyStart : 0, g_elite.alarmAt ? Now() - g_elite.alarmAt : 0, (int)g_elite.noose, g_mKills, N<int>(N_GET_PLAYER_WANTED_LEVEL, Player()));
        }
        else if (a[0] == "hurtally" && a.size() > 1) {   // hurtally <hp>: Rashkovsky loses that much health (test)
            if (g_mAlly && Exists(g_mAlly)) N(N_SET_ENTITY_HEALTH, g_mAlly, N<int>(N_GET_ENTITY_HEALTH, g_mAlly) - std::atoi(a[1].c_str()), 0, 0);
        }
        else if (a[0] == "ram" && a.size() > 1) {   // ram <m/s>: the car you drive goes straight on at that speed, to crash it (test)
            int v = MyVehicle(); if (v) N(N_SET_VEHICLE_FORWARD_SPEED, v, F(1));
            Log("ram: vehicle %d health %d of %d", v, v ? N<int>(N_GET_ENTITY_HEALTH, v) : 0, v ? N<int>(N_GET_ENTITY_MAX_HEALTH, v) : 0);
        }
        else if (a[0] == "mskip") {   // mskip: the mission's current step done (test)
            if (g_drill.on) DrillEnd();
            if (g_hack.on) HackEnd();
            if (g_mActive) { N(N_FREEZE_ENTITY_POSITION, Me(), 0); NextStep(); }
            if (!g_mActive) N(N_CLEAR_PLAYER_WANTED_LEVEL, Player());
        }
        else if (a[0] == "doorslide" && a.size() > 6) HgDoorSlide(a[1].c_str(), F(2), F(3), F(4), F(5), F(6));   // doorslide model x y z dx dy (test)
        else if (a[0] == "doorlock" && a.size() > 5) HgDoorLock(a[1].c_str(), F(2), F(3), F(4), a[5] == "1");   // doorlock model x y z 0|1 (test)
        else if (a[0] == "doorturn" && a.size() > 5) HgDoorTurn(a[1].c_str(), F(2), F(3), F(4), F(5));         // doorturn model x y z heading (test)
        else if (a[0] == "walkto" && a.size() > 3) N(N_TASK_FOLLOW_NAV_MESH_TO_COORD, Me(), F(1), F(2), F(3), 1.f, 20000, 0.5f, 0, 0.f);   // walkto x y z: on foot (does a door let you through?)
        else if (a[0] == "objs" && a.size() > 1) {   // objs r [x y z]: every object of the map around there (model hash, place, heading), in the log (test)
            static int (*all)(int *, int) = reinterpret_cast<int (*)(int *, int)>(GetProcAddress(GetModuleHandleA("ScriptHookV.dll"), "?worldGetAllObjects@@YAHPEAHH@Z"));
            static int list[4096]; int n = all ? all(list, 4096) : 0; Vec3 c = a.size() > 4 ? V3(F(2), F(3), F(4)) : Pos(Me());
            Log("objs: %d in all", n);
            for (int i = 0; i < n; ++i) { Vec3 o = Pos(list[i]); if (Dist(o, c) < F(1)) Log("obj %08x %.3f %.3f %.3f h %.1f", N<uint32_t>(N_GET_ENTITY_MODEL, list[i]), o.x, o.y, o.z, N<float>(N_GET_ENTITY_HEADING, list[i])); }
        }
        else if (a[0] == "objfind" && a.size() > 5) {   // objfind model x y z r: the closest object of a model there (doors for the heists)
            uint32_t m = Joaat(a[1].c_str());
            int o = N<int>(N_GET_CLOSEST_OBJECT_OF_TYPE, F(2), F(3), F(4), F(5), m, 0, 0, 0);
            Vec3 op = o ? Pos(o) : Vec3{};
            Log("objfind %s: %d at %.3f %.3f %.3f heading %.1f", a[1].c_str(), o, op.x, op.y, op.z, o ? N<float>(N_GET_ENTITY_HEADING, o) : 0.f);
        }
        else if (a[0] == "heiststart" && a.size() > 1) { g_heistReadyAt = 0; g_heistTest = true; g_heistDiff = a.size() > 2 ? std::atoi(a[2].c_str()) : 1; StartHeist(std::atoi(a[1].c_str()) % NHEISTS); g_heistTest = false; }   // heiststart <h>: its current stage, no lobby (test)
        else if (a[0] == "hbstage") {   // hbstage [h s]: log the heists' stages, or set one and save it (test: set it back after)
            if (a.size() > 2) { int h = std::atoi(a[1].c_str()) % NHEISTS; g_heistStage[h] = std::clamp(std::atoi(a[2].c_str()), 0, HEISTS[h].stages - 1); g_hb.heist = h; Save(); }
            std::string t; for (int h = 0; h < NHEISTS; ++h) t += std::to_string(g_heistStage[h]) + " ";
            Log("heist stages: %s", t.c_str());
        }
        else if (a[0] == "racepad" && a.size() > 1) {   // racepad <n>: the race car 8 m before stunt pad n, at it, 25 m/s (test)
            int k = std::atoi(a[1].c_str());
            if (g_race.phase == RP_RACING && k >= 0 && k < (int)g_race.pads.size() && Exists(g_race.veh)) {
                int pad = g_race.pads[k].first;
                Vec3 p = Pos(pad); float h = N<float>(N_GET_ENTITY_HEADING, pad);
                Vec3 s = V3(p.x + std::sin(h * 0.0174533f) * 8.f, p.y - std::cos(h * 0.0174533f) * 8.f, p.z + 1.f);
                N(N_SET_ENTITY_COORDS, g_race.veh, s.x, s.y, s.z, 0, 0, 0, 0);
                N(N_SET_ENTITY_HEADING, g_race.veh, h);
                N(N_SET_VEHICLE_FORWARD_SPEED, g_race.veh, 25.f);
                Log("racepad %d of %d: %.1f %.1f %.1f h %.0f", k, (int)g_race.pads.size(), p.x, p.y, p.z, h);
            }
        }
        else if (a[0] == "racelobby" && a.size() > 1) {   // racelobby <file.xml>: that race's lobby (test)
            RefreshRaceList();
            for (int i = 0; i < (int)g_raceList.size(); ++i) if (g_raceList[i].file == a[1]) { OpenRaceCorona(i); break; }
        }
        else if (a[0] == "raceopts" && a.size() > 5) {   // raceopts tod weather traffic catchup slip: the next race's lobby options (test)
            g_raceNextOpts.tod = std::atoi(a[1].c_str()); g_raceNextOpts.weather = std::atoi(a[2].c_str()); g_raceNextOpts.traffic = std::atoi(a[3].c_str());
            g_raceNextOpts.catchup = a[4] == "1"; g_raceNextOpts.slip = a[5] == "1";
        }
        else if (a[0] == "racesolo") RaceStartSolo(a.size() > 1 ? a[1] : "", a.size() > 2 ? std::atoi(a[2].c_str()) : 1, a.size() > 3 ? a[3] : "");   // racesolo <file.xml> [laps] [vehicle]
        else if (a[0] == "racehost") RaceHostOnline(a.size() > 1 ? a[1] : "", a.size() > 2 ? std::atoi(a[2].c_str()) : 1, a.size() > 3 ? a[3] : "");
        else if (a[0] == "racestart") RaceHostStart();
        else if (a[0] == "dmhost" && a.size() > 3) DmHost(std::atoi(a[1].c_str()) % NDM_ARENAS, std::max(1, std::atoi(a[2].c_str())), std::atoi(a[3].c_str()) % 3);   // dmhost <arena> <minutes> <loadout>: a deathmatch lobby (test)
        else if (a[0] == "dmstart") DmHostStart();
        else if (a[0] == "lobbyquit") {   // lobbyquit: the open lobby (corona) and a deathmatch / race / survival lobby we host closed (test)
            if (CoronaActive()) CloseCorona(true);
            if (g_dm.phase == DP_LOBBY) { if (LO().jobUpdate) LO().jobUpdate(COOP_CLOSED, 0, 0, 0, 0, ""); g_dm = DmRun(); }
            if (g_race.phase == RP_LOBBY) { if (LO().jobUpdate) LO().jobUpdate(COOP_CLOSED, 0, 0, 0, 0, ""); g_race = RaceRun(); }
            if (g_sv.phase == SVP_LOBBY) { if (LO().jobUpdate) LO().jobUpdate(COOP_CLOSED, 0, 0, 0, 0, ""); g_sv = SvRun(); }
            if (g_aw.phase == AWP_LOBBY) { if (LO().jobUpdate) LO().jobUpdate(COOP_CLOSED, 0, 0, 0, 0, ""); g_aw = AwRun(); }
            Log("lobbyquit: dm %d race %d sv %d", g_dm.phase, g_race.phase, g_sv.phase);
        }
        else if (a[0] == "dmstat") { auto sc = DmScores(); std::string t; for (auto &x : sc) t += " " + x.name + " " + std::to_string(x.kills) + "/" + std::to_string(x.deaths); Log("dmstat: phase %d health %d armour %d dead %d:%s", g_dm.phase, N<int>(N_GET_ENTITY_HEALTH, Me()), N<int>(N_GET_PED_ARMOUR, Me()), (int)Dead(Me()), t.c_str()); }
        else if ((a[0] == "shootveh" || a[0] == "explodeveh") && LO().getPlayers && LO().getPlayerPed) {   // shootveh [n] / explodeveh: your rifle bullets / a rocket's explosion of yours on the nearest other player's car (test)
            int me = Me(), best = 0; float bd = 1e9f;
            for (auto &line : Split(CoopFetch(LO().getPlayers), '\n')) {
                std::vector<std::string> f = Split(line, '|');
                if (f.empty()) continue;
                int ped = LO().getPlayerPed((unsigned)std::strtoul(f[0].c_str(), nullptr, 10));
                if (!ped || !Exists(ped) || !NB(N<int>(N_IS_PED_IN_ANY_VEHICLE, ped, 0))) continue;
                int v = N<int>(N_GET_VEHICLE_PED_IS_IN, ped, 0);
                if (Exists(v) && Dist(Pos(v), Pos(me)) < bd) { bd = Dist(Pos(v), Pos(me)); best = v; }
            }
            if (!best) Log("%s: no other player's car here", a[0].c_str());
            else {
                Vec3 t = Pos(best);
                if (a[0] == "explodeveh") N(N_ADD_OWNED_EXPLOSION, me, t.x, t.y, t.z, 4, 1.f, 1, 0, 1.f);
                else { int n = a.size() > 1 ? std::atoi(a[1].c_str()) : 5; for (int k = 0; k < n; ++k) { N(N_SHOOT_SINGLE_BULLET_BETWEEN_COORDS_IGNORE_ENTITY, t.x, t.y, t.z + 2.2f, t.x, t.y, t.z, 40, 1, Joaat("weapon_carbinerifle"), me, 0, 1, 2000.f, me, 0); Wait(80); } }
                Wait(300);
                Log("%s: car %d at %.1f m: body %.0f engine %.0f dead %d", a[0].c_str(), best, bd, N<float>(N_GET_VEHICLE_BODY_HEALTH, best), N<float>(N_GET_VEHICLE_ENGINE_HEALTH, best), (int)Dead(best));
            }
        }
        else if (a[0] == "mycarstate") {   // the car you are in: its health, who last damaged it with a weapon (test)
            int v = InAnyVehicle() ? N<int>(N_GET_VEHICLE_PED_IS_IN, Me(), 0) : 0;
            Log("mycarstate: in a car %d body %.0f engine %.0f dead %d | you dead %d health %d | last vehicle attacker %u | wanted %d arrested %d", (int)(v != 0), v ? N<float>(N_GET_VEHICLE_BODY_HEALTH, v) : -1.f, v ? N<float>(N_GET_VEHICLE_ENGINE_HEALTH, v) : -1.f, v ? (int)Dead(v) : 0,
                (int)Dead(Me()), N<int>(N_GET_ENTITY_HEALTH, Me()), LO().lastVehicleAttacker ? LO().lastVehicleAttacker(10000) : 0u,
                N<int>(N_GET_PLAYER_WANTED_LEVEL, Player()), N<int>(N_IS_PLAYER_BEING_ARRESTED, Player(), 1));
        }
        else if (a[0] == "setwanted" && a.size() > 1) {   // setwanted <0-5>: that wanted level now (test)
            int w = std::atoi(a[1].c_str());
            if (w <= 0) N(N_CLEAR_PLAYER_WANTED_LEVEL, Player());
            else { N(N_SET_PLAYER_WANTED_LEVEL, Player(), w > 5 ? 5 : w, 0); N(N_SET_PLAYER_WANTED_LEVEL_NOW, Player(), 0); }
            Log("setwanted: %d", N<int>(N_GET_PLAYER_WANTED_LEVEL, Player()));
        }
        else if (a[0] == "shootpeds" && a.size() > 1) {   // shootpeds <radius>: a real rifle bullet of yours into every other ped that near (another player's puppet), so the hit counts as yours (test)
            static int peds[1024];
            int n = shv_worldGetAllPeds(peds, 1024), k = 0, me = Me();
            Vec3 m = Pos(me);
            float rad = (float)std::atof(a[1].c_str());
            for (int i = 0; i < n; ++i) {
                int p = peds[i];
                if (p == me || !Exists(p) || Dead(p)) continue;
                Vec3 t = Pos(p);
                if (Dist(m, t) > rad) continue;
                N(N_SHOOT_SINGLE_BULLET_BETWEEN_COORDS_IGNORE_ENTITY, t.x, t.y, t.z + 1.0f, t.x, t.y, t.z + .2f, 40, 1, Joaat("weapon_carbinerifle"), me, 0, 1, 2000.f, me, 0);
                ++k;
            }
            Log("shootpeds: %d shot", k);
        }
        else if (a[0] == "acid") {   // acid [key value]: the Acid Lab / First Dose state (fd own upg sup stock10)
            if (a.size() > 2) { AcidSet(a[1].c_str(), std::atoi(a[2].c_str())); Save(); }
            Log("acid: fd %d own %d upg %d sup %d stock %d/%d truck %d inFreak %d inLab %d arena_ap %d", AcidGet("fd"), AcidGet("own"), AcidGet("upg"), AcidGet("sup"), AcidUnits(), ACID_MAX,
                g_acidTruck, (int)g_inFreak, (int)g_inLab, AcidGet("arena_ap"));
        }
        else if (a[0] == "acidclear") { for (auto it = g_cust.begin(); it != g_cust.end();) { if (!it->first.compare(0, 6, "@acid|")) it = g_cust.erase(it); else ++it; } Save(); Log("acid: state cleared"); }
        else if (a[0] == "freak") FreakEnter();
        else if (a[0] == "freakout") FreakLeave();
        else if (a[0] == "acidlab") AcidLabEnter();
        else if (a[0] == "acidout") AcidLabLeave();
        else if (a[0] == "acidtruck") AcidTruckRequest();
        else if (a[0] == "acidret") AcidTruckReturn();
        else if (a[0] == "sprite" && a.size() > 2) {   // sprite <dict> <texture>: its resolution, drawn for 5 s
            N(N_REQUEST_STREAMED_TEXTURE_DICT, a[1].c_str(), 0);
            for (int i = 0; i < 80 && !NB(N<int>(N_HAS_STREAMED_TEXTURE_DICT_LOADED, a[1].c_str())); ++i) Wait(50);
            Vec3 r = N<Vec3>(N_GET_TEXTURE_RESOLUTION, a[1].c_str(), a[2].c_str());
            Log("sprite %s/%s: loaded %d resolution %.0f x %.0f", a[1].c_str(), a[2].c_str(), (int)NB(N<int>(N_HAS_STREAMED_TEXTURE_DICT_LOADED, a[1].c_str())), r.x, r.y);
            for (int t0 = Now(); Now() - t0 < 5000;) { N(N_DRAW_SPRITE, a[1].c_str(), a[2].c_str(), 0.5f, 0.5f, 0.15f, 0.26f, 0.f, 255, 255, 255, 255, 0, 0); Wait(0); }
        }
        else if (a[0] == "dose") StartFirstDose(std::max(0, std::min(5, std::atoi(rest.c_str()))));
        else if (a[0] == "cmsweep" && a.size() > 2) {   // cmsweep <contact> <from>: is each target reachable? (test) the log tells
            int c = std::atoi(a[1].c_str()) % NCONTACTS;
            for (int i = std::atoi(a[2].c_str()); i < CONTACTS[c].count; ++i) {
                const ContactMission &cm = CONTACTS[c].missions[i];
                N(N_SET_ENTITY_COORDS_NO_OFFSET, Me(), cm.x, cm.y, cm.z + 2.f, 0, 0, 0);
                Wait(1500);
                Vec3 r = ReachableSpot(V3(cm.x, cm.y, cm.z));
                Log("cmsweep %s: %s target %.0f %.0f %.0f -> %.0f %.0f %.0f (%.0f m)", CONTACTS[c].name, cm.name, cm.x, cm.y, cm.z, r.x, r.y, r.z, Dist(r, V3(cm.x, cm.y, cm.z)));
            }
        }
        else if (a[0] == "cm" && a.size() > 2) { int c = std::atoi(a[1].c_str()) % NCONTACTS; StartContactMission(c, std::min(std::atoi(a[2].c_str()), CONTACTS[c].count - 1)); }   // cm <contact> <mission>
        else if (a[0] == "sv" && a.size() > 1) SvHost(std::max(0, std::min(NSV_LOCS - 1, std::atoi(a[1].c_str()))), a.size() > 2 && a[2] == "solo");   // sv <place> [solo]
        else if (a[0] == "svstart") SvHostStart();
        else if (a[0] == "svkill") {   // svkill: a real bullet of yours into every survival enemy alive, so the kills count (test)
            int n = 0;
            for (int p : g_sv.peds) if (Exists(p) && !Dead(p)) {
                Vec3 t = Pos(p);
                N(N_SHOOT_SINGLE_BULLET_BETWEEN_COORDS_IGNORE_ENTITY, t.x, t.y, t.z + 1.2f, t.x, t.y, t.z + .6f, 500, 1, Joaat("weapon_heavysniper"), Me(), 0, 1, 2000.f, Me(), 0);
                ++n;
            }
            Log("svkill: %d shot, kills %d", n, g_sv.kills);
        }
        else if (a[0] == "arena") {   // arena [theme map light vehicle bots minutes]: Arena War solo (test)
            for (int k = 0; k < 8 && k + 1 < (int)a.size(); ++k) g_awSel[k] = std::atoi(a[k + 1].c_str());   // ... minutes-index mode traps
            AwStart(false);
        }
        else if (a[0] == "arenaquit") { if (g_aw.phase != AWP_NONE) { if (g_aw.solo) AwFinish(); else g_aw.endAt = Now(); } }   // online: the event's time is up (the host passes the job)
        else if (a[0] == "arenahost") {   // arenahost [theme map light vehicle bots minutes-index mode traps]: an Arena War lobby open to the session (test)
            for (int k = 0; k < 8 && k + 1 < (int)a.size(); ++k) g_awSel[k] = std::atoi(a[k + 1].c_str());
            AwStart(true);
            Log("arenahost: phase %d solo %d job %u kind %d", g_aw.phase, (int)g_aw.solo, g_coop.id, g_coop.kind);
        }
        else if (a[0] == "arenastart") { Log("arenastart: members '%s'", g_coop.members.c_str()); AwHostStart(); }   // the lobby's start (test)
        else if (a[0] == "awtrapcam" && a.size() > 1) { AwTrapCamSet(std::atoi(a[1].c_str())); Log("awtrapcam: %d (in the box %d, camera %d, %d traps), you at %.1f %.1f %.1f health %d", g_aw.trapCam, (int)g_aw.inBox, (int)(g_aw.boxCam != 0), (int)g_aw.trapList.size(), Pos(Me()).x, Pos(Me()).y, Pos(Me()).z, N<int>(N_GET_ENTITY_HEALTH, Me())); }   // the box's Trap Cam on that trap (-1: the box's view) (test)
        else if (a[0] == "awwheel") { AwWheelSpin(a.size() > 1 ? std::atoi(a[1].c_str()) : -1); Log("awwheel: prize %d until %d ms (in the box %d, spins %d)", g_aw.wheelPrize, std::max(0, g_aw.wheelUntil - Now()), (int)g_aw.inBox, g_aw.wheelSpins); }   // awwheel [0-6]: the box's wheel spun (a number: that prize, free; 6 a tee) (test)
        else if (a[0] == "awcareer") {   // awcareer [ap <n> | wear <i> | lvl <n>]: the Arena career (test)
            if (a.size() > 2 && a[1] == "ap") { AcidSet("arena_ap", std::atoi(a[2].c_str())); AwCareerCheck(); }
            else if (a.size() > 2 && a[1] == "lvl") AcidSet("arena_lvl", std::atoi(a[2].c_str()));
            else if (a.size() > 2 && a[1] == "wear") { bool ok = AwOutfitWear(std::atoi(a[2].c_str())); Log("awcareer wear %s: %s", a[2].c_str(), ok ? "ok" : "missing parts"); }
            else if (a.size() > 1 && a[1] == "all") {   // every outfit's parts found?
                int n, bad = 0; const AwOutfitDef *o = AwOutfits(n);
                for (int i = 0; i < n; ++i) for (int k = 0; k < o[i].nParts; ++k) { int d, t; if (o[i].parts[k].name && !AwItemFind(o[i].parts[k].kind, o[i].parts[k].slot, o[i].parts[k].name, d, t)) ++bad; }
                Log("awcareer all: %d outfits, %d parts missing", n, bad);
            }
            std::vector<int> u = AwOutfitsUnlocked(); std::string names;
            for (const auto &r : AW_REWARDS) names += std::to_string(r.level) + " " + AwFamilyName(r.family) + "; ";
            Log("awcareer: level %d (stored %d), %d unlocked | %s| %s", AwLevel(AwApGet()), AcidGet("arena_lvl"), (int)u.size(), names.c_str(), AwCareerLine().c_str());
        }
        else if (a[0] == "awtees") {   // awtees [reset | wear <k> | won <mask>]: the wheel's tees (test)
            if (a.size() > 1 && a[1] == "reset") AcidSet("arena_tees", 0);
            else if (a.size() > 2 && a[1] == "wear") { AwTeeWear(std::atoi(a[2].c_str())); Log("awtees wear: %s", AwTeeName(std::atoi(a[2].c_str())).c_str()); }
            else if (a.size() > 2 && a[1] == "won") AcidSet("arena_tees", std::atoi(a[2].c_str()));
            std::string names; for (int k = 0; k < AW_TEE_N; ++k) if (AwTeesWon() >> k & 1) names += AwTeeName(k) + "; ";
            Log("awtees: top %d, won 0x%05X: %s| tops %d now %d.%d arms %d undershirt %d", AwTeeDrawable(), AwTeesWon(), names.c_str(), N<int>(N_GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS, Me(), 11),
                N<int>(N_GET_PED_DRAWABLE_VARIATION, Me(), 11), N<int>(N_GET_PED_TEXTURE_VARIATION, Me(), 11), N<int>(N_GET_PED_DRAWABLE_VARIATION, Me(), 3), N<int>(N_GET_PED_DRAWABLE_VARIATION, Me(), 8));
        }
        else if (a[0] == "awgadget" && a.size() > 1) { bool ok = AwGadgetStart(std::atoi(a[1].c_str())); Log("awgadget %s: %d", a[1].c_str(), (int)ok); }   // 1 RC Bandito, 2 Battle Drone, 3 turret (test)
        else if (a[0] == "awgadgetend") AwGadgetEnd();
        else if (a[0] == "awmine") AwRcMine();        // the RC Bandito drops a mine (test)
        else if (a[0] == "awemp") AwDronePulse();     // the drone's pulse (test)
        else if (a[0] == "awaim" && a.size() > 2) {   // awaim peer <i> | <yaw> <pitch>: the drone's / turret's aim (test)
            if (a[1] == "peer" && std::atoi(a[2].c_str()) < (int)g_aw.botList.size() && Exists(g_aw.botList[std::atoi(a[2].c_str())].veh)) {
                Vec3 t = Pos(g_aw.botList[std::atoi(a[2].c_str())].veh), p = g_aw.gadPos;
                g_aw.gadYaw = std::atan2(-(t.x - p.x), t.y - p.y) * 57.2958f;
                g_aw.gadPitch = std::atan2(t.z - p.z, std::hypot(t.x - p.x, t.y - p.y)) * 57.2958f;
            } else { g_aw.gadYaw = F(1); g_aw.gadPitch = F(2); }
            Log("awaim: yaw %.1f pitch %.1f", g_aw.gadYaw, g_aw.gadPitch);
        }
        else if (a[0] == "awshoot") { int n = a.size() > 1 ? std::atoi(a[1].c_str()) : 1; for (int k = 0; k < n; ++k) { g_aw.gadgetNext = 0; g_aw.gadgetSendAt = 0; AwTurretShot(); Wait(60); } }   // awshoot [n]: the turret fires (test)
        else if (a[0] == "awdrone" && a.size() > 2) {   // awdrone x y z | peer <i>: the drone moved there / 4 m over that car (test)
            if (a[1] == "peer") { int i = std::atoi(a[2].c_str()); if (i >= 0 && i < (int)g_aw.botList.size() && Exists(g_aw.botList[i].veh)) { g_aw.gadPos = Pos(g_aw.botList[i].veh); g_aw.gadPos.z += 4.f; } }
            else g_aw.gadPos = V3(F(1), F(2), F(3));
            Log("awdrone: at %.1f %.1f %.1f", g_aw.gadPos.x, g_aw.gadPos.y, g_aw.gadPos.z);
        }
        else if (a[0] == "awgstate") {   // the box's gadget, the wheel, my car's health (test)
            Vec3 gp = Exists(g_aw.gadgetVeh) ? Pos(g_aw.gadgetVeh) : g_aw.gadPos;
            int mines = 0; for (auto &t : g_aw.trapList) if (t.once && Exists(t.obj)) ++mines;
            Log("awgstate: gadget %d (%d s left) car %d prop %d cam %d at %.1f %.1f %.1f mines left %d dropped mines out %d traps %d | wheel spins %d | in the box %d box cam %d | my car body %.0f engine %.0f emp %d ms hit by '%s' | you at %.1f %.1f %.1f in a car %d",
                g_aw.gadget, std::max(0, g_aw.gadgetUntil - Now()) / 1000, (int)Exists(g_aw.gadgetVeh), (int)Exists(g_aw.gadgetObj), (int)(g_aw.gadgetCam != 0), gp.x, gp.y, gp.z, g_aw.gadgetMines, mines, (int)g_aw.trapList.size(),
                g_aw.wheelSpins, (int)g_aw.inBox, (int)(g_aw.boxCam != 0),
                Exists(g_aw.myVeh) ? N<float>(N_GET_VEHICLE_BODY_HEALTH, g_aw.myVeh) : -1.f, Exists(g_aw.myVeh) ? N<float>(N_GET_VEHICLE_ENGINE_HEALTH, g_aw.myVeh) : -1.f, std::max(0, g_aw.empUntil - Now()), g_aw.hitBy.c_str(),
                Pos(Me()).x, Pos(Me()).y, Pos(Me()).z, (int)InAnyVehicle());
            for (size_t i = 0; i < g_aw.botList.size(); ++i) { const AwBot &b = g_aw.botList[i]; if (Exists(b.veh)) Log("  car %d: body %.0f engine %.0f emp %d ms drone seen %d ms ago", (int)i, N<float>(N_GET_VEHICLE_BODY_HEALTH, b.veh), N<float>(N_GET_VEHICLE_ENGINE_HEALTH, b.veh), std::max(0, b.empUntil - Now()), b.gadAt ? Now() - b.gadAt : -1); }
        }
        else if (a[0] == "awtrapfire") { g_aw.trapCamAt = 0; AwTrapCamFire(); }   // the trap in view set off (test)
        else if (a[0] == "awtrapstate") { for (size_t i = 0; i < g_aw.trapList.size(); ++i) { const AwTrap &t = g_aw.trapList[i]; Log("  trap %d: %s at %.1f %.1f %.1f there %d forced %d ms fire %d", (int)i, AW_TRAP_NAMES[t.kind], t.p.x, t.p.y, t.p.z, (int)Exists(t.obj), std::max(0, t.forcedUntil - Now()), t.fire); } }   // the traps and their state (test)
        else if (a[0] == "awwreck") { if (Exists(g_aw.myVeh)) N(N_EXPLODE_VEHICLE, g_aw.myVeh, 1, 0); }   // your arena car goes up (test)
        else if (a[0] == "awtime" && a.size() > 1) { g_aw.myTime = std::atoi(a[1].c_str()) * 1000; }   // Buzzer Beater: your time left, in seconds (test)
        else if (a[0] == "awwatch" && a.size() > 1) {   // awwatch 0|1: join other players' events as a contender / only to watch (test)
            g_awWatch = std::atoi(a[1].c_str()) != 0;
            Log("awwatch: %d (can watch %d)", g_awWatch, (int)AwCanWatch());
        }
        else if (a[0] == "awnet") {   // Arena War between players: what this game knows (test)
            { std::string vs; for (auto &v : g_awViewers) vs += v + ","; Log("awnet: watching %d viewers [%s] of job %u (job %u)", (int)g_aw.viewer, vs.c_str(), g_awViewersJob, g_coop.id); }
            std::string ro; for (auto &r : g_aw.roster) ro += r + ",";
            std::string bb; for (int k : g_aw.bbCps) bb += std::to_string(k) + ",";
            Log("awnet: mode %d phase %d host %d solo %d layout %d roster [%s] me %d side %d partner '%s' score %d/%d kills %d deaths %d lives %d time %d out %d box %d place %d cps %d traps %d",
                g_aw.mode, g_aw.phase, (int)g_aw.host, (int)g_aw.solo, (int)g_aw.layout, ro.c_str(), g_aw.rosterIdx, g_aw.side, g_aw.partner.c_str(), g_aw.score, g_aw.botScore, g_aw.kills, g_aw.deaths,
                g_aw.myLives, g_aw.myTime / 1000, (int)g_aw.myOut, (int)g_aw.inBox, g_aw.myPlace, (int)g_aw.cps.size(), (int)g_aw.trapList.size());
            Log("awnet: bomb %d (%d ms) flag %d (%.1f %.1f %.1f) claims %d/%d by '%s'/'%s' ball %d owner '%s' round %d s buzzer cps [%s] ends in %d s",
                g_aw.bombHolder, g_aw.bombEnds - Now(), g_aw.flagCarrier, g_aw.flag.x, g_aw.flag.y, g_aw.flag.z, g_aw.objSeq[0], g_aw.objSeq[1], g_aw.objBy[0].c_str(), g_aw.objBy[1].c_str(),
                (int)Exists(g_aw.ball), g_aw.ballOwner.c_str(), (g_aw.roundEnds - Now()) / 1000, bb.c_str(), (g_aw.endAt - Now()) / 1000);
            for (size_t i = 0; i < g_aw.botList.size(); ++i) {
                const AwBot &b = g_aw.botList[i];
                Log("  player %d: %s netId %u ped %d car %d (%.1f m) side %d team %d cp %d score %d lives %d time %d s out %d box %d finished %d kills %d", (int)i, b.name.c_str(), b.netId, (int)Exists(b.ped), (int)Exists(b.veh),
                    Exists(b.veh) ? Dist(Pos(b.veh), Pos(Me())) : -1.f, b.side, b.team, b.cp, b.score, b.lives, b.timeMs / 1000, (int)b.out, (int)b.inBox, b.finished, b.kills);
            }
            std::vector<DmScore> sc = DmScores();
            for (auto &x : sc) Log("  standing: %s %d %d%s", x.name.c_str(), x.kills, x.deaths, x.me ? " (me)" : "");
        }
        else if (a[0] == "awfloors" && a.size() > 1 && g_aw.phase == AWP_NONE) {   // awfloors <theme>: load each map, log the floor heights at the centre and 25 m out
            int th = std::max(0, std::min(2, std::atoi(a[1].c_str()))), me = Me();
            Vec3 back = Pos(me); float bh = N<float>(N_GET_ENTITY_HEADING, me);
            N(N_FREEZE_ENTITY_POSITION, me, 1);
            for (int m = 0; m < AW_THEMES[th].maps; ++m) {
                int id = AwLoadArena(th, m, 0);
                N(N_SET_ENTITY_COORDS, me, AW_CENTRE.x, AW_CENTRE.y, 150.f, 0, 0, 0, 0);   // as AwBegin does
                for (int i = 0; i < 40; ++i) { N(N_FORCE_ROOM_FOR_ENTITY, me, id, AW_ROOM); N(N_FORCE_ROOM_FOR_GAME_VIEWPORT, id, AW_ROOM); N(N_REQUEST_COLLISION_AT_COORD, AW_CENTRE.x, AW_CENTRE.y, 120.f); Wait(50); }
                float fz = AwFindFloor(); g_aw.floorZ = fz;
                float h = 0.f; Vec3 sp = AwSpawnPoint(h);
                Log("awfloors %s map %d: floor %.1f, a spawn at %.1f %.1f %.1f", AW_THEMES[th].name, m + 1, fz, sp.x, sp.y, sp.z);
                g_aw = AwRun();
            }
            N(N_CLEAR_ROOM_FOR_ENTITY, me);
            N(N_FREEZE_ENTITY_POSITION, me, 0);
            Teleport(back.x, back.y, back.z, bh);
        }
        else if (a[0] == "awroom" && a.size() > 2 && g_aw.phase == AWP_NONE) {   // awroom <map> <z> [force 0/1]: stand at the centre at that height, log the room the game puts you in
            static Vec3 s_back = V3(0, 0, 0); static float s_bh = 0.f;
            int me = Me();
            if (s_back.x == 0.f) { s_back = Pos(me); s_bh = N<float>(N_GET_ENTITY_HEADING, me); }
            int id = AwLoadArena(0, std::atoi(a[1].c_str()), 0);
            N(N_CLEAR_ROOM_FOR_ENTITY, me); N(N_CLEAR_ROOM_FOR_GAME_VIEWPORT);
            N(N_FREEZE_ENTITY_POSITION, me, 1);
            N(N_SET_ENTITY_COORDS, me, AW_CENTRE.x + 20.f, AW_CENTRE.y, F(2), 0, 0, 0, 0);
            bool force = a.size() > 3 && a[3] == "1";
            for (int i = 0; i < 60; ++i) { if (force) { N(N_FORCE_ROOM_FOR_ENTITY, me, id, AW_ROOM); N(N_FORCE_ROOM_FOR_GAME_VIEWPORT, id, AW_ROOM); } Wait(50); }
            Log("awroom z %.1f: interior %d room 0x%08X (arena %d)", F(2), N<int>(N_GET_INTERIOR_FROM_ENTITY, me), (unsigned)N<int>(N_GET_ROOM_KEY_FROM_ENTITY, me), id);
        }
        else if (a[0] == "awview" && a.size() > 2 && g_aw.phase == AWP_NONE) {   // awview <theme> <map>: stand 3 m over the floor at the centre (then awroomend x y z h)
            int me = Me(), th = std::max(0, std::min(2, std::atoi(a[1].c_str())));
            int id = AwLoadArena(th, std::atoi(a[2].c_str()) % AW_THEMES[th].maps, 2);
            N(N_FREEZE_ENTITY_POSITION, me, 1);
            N(N_SET_ENTITY_COORDS, me, AW_CENTRE.x - 30.f, AW_CENTRE.y, 120.f, 0, 0, 0, 0);
            for (int i = 0; i < 40; ++i) { N(N_FORCE_ROOM_FOR_ENTITY, me, id, AW_ROOM); N(N_FORCE_ROOM_FOR_GAME_VIEWPORT, id, AW_ROOM); Wait(50); }
            float gz = GroundAt(AW_CENTRE.x - 30.f, AW_CENTRE.y, 140.f, 100.f);
            N(N_SET_ENTITY_COORDS, me, AW_CENTRE.x - 30.f, AW_CENTRE.y, gz + 3.f, 0, 0, 0, 0);
            N(N_SET_ENTITY_HEADING, me, 270.f);
            N(N_SET_GAMEPLAY_CAM_RELATIVE_HEADING, 0.f); N(N_SET_GAMEPLAY_CAM_RELATIVE_PITCH, -10.f, 1.f);
            for (int i = 0; i < 40; ++i) { N(N_FORCE_ROOM_FOR_ENTITY, me, id, AW_ROOM); N(N_FORCE_ROOM_FOR_GAME_VIEWPORT, id, AW_ROOM); Wait(50); }
            Log("awview %s map %s: floor %.1f", AW_THEMES[th].name, a[2].c_str(), gz);
        }
        else if (a[0] == "awprobe" && a.size() > 2) {   // awprobe x y: the ground found from several start heights
            std::string line;
            for (float top : {200.f, 170.f, 160.f, 150.f, 145.f, 140.f, 130.f, 120.f}) { char b2[32]; std::snprintf(b2, sizeof b2, " %.0f:%.1f", top, GroundAt(F(1), F(2), top, -1.f)); line += b2; }
            Log("awprobe %.1f %.1f:%s", F(1), F(2), line.c_str());
        }
        else if (a[0] == "awroomend") { int me = Me(); N(N_CLEAR_ROOM_FOR_ENTITY, me); N(N_CLEAR_ROOM_FOR_GAME_VIEWPORT); N(N_FREEZE_ENTITY_POSITION, me, 0); Teleport(F(1), F(2), F(3), F(4)); }
        else if (a[0] == "awtraps") {   // where the traps are, and how far from you
            for (auto &t : g_aw.trapList) Log("  trap %d at %.1f %.1f %.1f, %.1f m, %s", t.kind, t.p.x, t.p.y, t.p.z, Dist(Pos(Me()), t.p), Exists(t.obj) ? "up" : "down");
            if (g_aw.mode == AWM_FLAGWAR) Log("  flag carrier %d at %.1f %.1f %.1f, score %d - %d, bases %.1f %.1f / bots %.1f %.1f", g_aw.flagCarrier, g_aw.flag.x, g_aw.flag.y, g_aw.flag.z, g_aw.score, g_aw.botScore,
                                              g_aw.myBase.x, g_aw.myBase.y, g_aw.botBase.x, g_aw.botBase.y);
        }
        else if (a[0] == "awgoto" && a.size() > 1 && Exists(g_aw.myVeh)) {   // awgoto trap <i> | flag | base: drop your car there (testing)
            Vec3 p = Pos(g_aw.myVeh);
            if (a[1] == "trap" && a.size() > 2 && std::atoi(a[2].c_str()) < (int)g_aw.trapList.size()) p = g_aw.trapList[std::atoi(a[2].c_str())].p;
            else if (a[1] == "flag") p = g_aw.flag;
            else if (a[1] == "base") p = g_aw.myBase;
            else if (a[1] == "tag") p = g_aw.tagZone;
            else if (a[1] == "pit") p = g_aw.pit;
            else if (a[1] == "peer" && a.size() > 2 && std::atoi(a[2].c_str()) < (int)g_aw.botList.size() && Exists(g_aw.botList[std::atoi(a[2].c_str())].veh)) { p = Pos(g_aw.botList[std::atoi(a[2].c_str())].veh); p.x += 2.4f; p.z -= 0.8f; }   // beside that player's car
            else if (a[1] == "bb" && !g_aw.bbCps.empty()) p = g_aw.cps[(size_t)g_aw.bbCps[0]];
            else if (a[1] == "goal") p = g_aw.goalBots;
            else if (a[1] == "ball" && Exists(g_aw.ball)) { Vec3 bp = Pos(g_aw.ball); p = V3(bp.x - (g_aw.goalBots.x - bp.x) * 0.1f, bp.y - (g_aw.goalBots.y - bp.y) * 0.1f, bp.z); }   // just behind it
            N(N_SET_ENTITY_COORDS, g_aw.myVeh, p.x, p.y, p.z + 1.f, 0, 0, 0, 0);
            Log("awgoto %s: %.1f %.1f %.1f", a[1].c_str(), p.x, p.y, p.z);
            if (a[1] == "peer" && a.size() > 2 && std::atoi(a[2].c_str()) < (int)g_aw.botList.size()) {   // how near the two cars ended up
                int pv = g_aw.botList[std::atoi(a[2].c_str())].veh;
                for (int k = 0; k < 3 && Exists(pv) && Exists(g_aw.myVeh); ++k) { Log("awgoto peer: %.2f m apart, touching %d", Dist(Pos(pv), Pos(g_aw.myVeh)), N<int>(N_IS_ENTITY_TOUCHING_ENTITY, g_aw.myVeh, pv)); Wait(150); }
            }
        }
        else if (a[0] == "awlaunch" && Exists(g_aw.myVeh)) {   // awlaunch [vz]: throw your car up and log its height for 1.5 s (testing the flippers)
            int v = g_aw.myVeh; float vz = a.size() > 1 ? F(1) : 13.f;
            Vec3 vel = N<Vec3>(N_GET_ENTITY_VELOCITY, v);
            if (a.size() > 2 && a[2] == "1") N(N_APPLY_FORCE_TO_ENTITY_CENTER_OF_MASS, v, 1, 0.f, 0.f, vz, 0, 0, 1, 1);   // an impulse relative to the mass
            else N(N_SET_ENTITY_VELOCITY, v, vel.x, vel.y, vz);
            std::string line;
            for (int i = 0; i < 15; ++i) { Wait(100); char b2[24]; std::snprintf(b2, sizeof b2, " %.1f/%.1f", Pos(v).z, N<Vec3>(N_GET_ENTITY_VELOCITY, v).z); line += b2; }
            Log("awlaunch %.0f: z/vz%s", vz, line.c_str());
        }
        else if (a[0] == "arenaabort") { if (g_aw.phase != AWP_NONE) AwCleanup(); }   // out of the arena with no results or rewards
        else if (a[0] == "arenacp") {   // Games Masters: drop your car on the current checkpoint
            if (!g_aw.cps.empty() && Exists(g_aw.myVeh)) { Vec3 c = g_aw.cps[(size_t)(g_aw.score + (g_aw.mode == AWM_WRECKIT ? 1 : 0)) % g_aw.cps.size()]; N(N_SET_ENTITY_COORDS, g_aw.myVeh, c.x, c.y, c.z + 0.5f, 0, 0, 0, 0); Log("arenacp: %.1f %.1f %.1f", c.x, c.y, c.z); }
        }
        else if (a[0] == "awprobe") {   // awprobe [x y]: what each way of probing the arena's floor finds (test)
            float x = a.size() > 2 ? F(1) : Pos(Me()).x, y = a.size() > 2 ? F(2) : Pos(Me()).y;
            for (int fl : {1, 1 | 16, 511, -1}) {
                int t = N<int>(N_START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE, x, y, 170.f, x, y, 85.f, fl, 0, 7);
                int hit = 0, ent = 0; Vec3 end{}, nrm{};
                if (t) N<int>(N_GET_SHAPE_TEST_RESULT, t, &hit, &end, &nrm, &ent);
                Log("awprobe %.1f %.1f: ray flags %d -> handle %d hit %d z %.2f entity %d", x, y, fl, t, hit, end.z, ent);
            }
            for (float top : {170.f, 140.f, 120.f, 110.f}) Log("awprobe: ground from %.0f -> %.2f", top, GroundAt(x, y, top, -1000.f));
            Log("awprobe: you at %.2f, room 0x%08X, interior %d", Pos(Me()).z, (unsigned)N<int>(N_GET_ROOM_KEY_FROM_ENTITY, Me()), N<int>(N_GET_INTERIOR_FROM_ENTITY, Me()));
        }
        else if (a[0] == "arenamodes") {   // the new modes' state (test)
            int alive = 0; for (auto &b : g_aw.botList) if (!b.out) ++alive;
            Log("arenamodes: mode %d score %d bots %d place %d lives %d box %d partner %d ball %d (%.1f %.1f %.1f) round %d s time %d s out %d alive bots %d",
                g_aw.mode, g_aw.score, g_aw.botScore, g_aw.mode == AWM_WRECKIT ? AwRacePlace() : g_aw.myPlace, g_aw.myLives, (int)g_aw.inBox, (int)Exists(g_aw.partnerVeh), (int)Exists(g_aw.ball),
                Exists(g_aw.ball) ? Pos(g_aw.ball).x : 0.f, Exists(g_aw.ball) ? Pos(g_aw.ball).y : 0.f, Exists(g_aw.ball) ? Pos(g_aw.ball).z : 0.f, (g_aw.roundEnds - Now()) / 1000, g_aw.myTime / 1000, (int)g_aw.myOut, alive);
            for (size_t i = 0; i < g_aw.botList.size(); ++i) { const AwBot &b = g_aw.botList[i]; Log("  bot %d: team %d cp %d finished %d lives %d time %d s out %d", (int)i, b.team, b.cp, b.finished, b.lives, b.timeMs / 1000, (int)b.out); }
        }
        else if (a[0] == "arenastat") {   // the event, then each bot: distance to you, speed, its car's health
            Log("arena: mode %d phase %d kills %d deaths %d score %d bomb %d bots %d interior %d room 0x%08X car health %d", g_aw.mode, g_aw.phase, g_aw.kills, g_aw.deaths, g_aw.score, g_aw.bombHolder, (int)g_aw.botList.size(), g_aw.interior,
                (unsigned)N<int>(N_GET_ROOM_KEY_FROM_ENTITY, Me()), Exists(g_aw.myVeh) ? N<int>(N_GET_ENTITY_HEALTH, g_aw.myVeh) : -1);
            for (size_t i = 0; i < g_aw.botList.size(); ++i) {
                const AwBot &b = g_aw.botList[i];
                if (!Exists(b.veh)) { Log("  bot %d: respawning", (int)i); continue; }
                Log("  bot %d: %.1f m, %.1f m/s, health %d", (int)i, Dist(Pos(b.veh), Pos(Me())), N<float>(N_GET_ENTITY_SPEED, b.veh), N<int>(N_GET_ENTITY_HEALTH, b.veh));
            }
        }
        else if (a[0] == "svquit") { if (g_sv.phase == SVP_LOBBY) { if (LO().jobUpdate) LO().jobUpdate(COOP_CLOSED, 0, 0, 0, 0, ""); g_sv = SvRun(); } else if (g_sv.phase != SVP_NONE) { if (g_sv.host) SvHostEnd(); SvFinish(); } }
        else if (a[0] == "svstat") Log("survival: phase %d wave %d cleared %d kills %d enemies %d/%d alive %d", g_sv.phase, g_sv.wave, g_sv.cleared, g_sv.kills, g_sv.spawned, g_sv.total, (int)g_sv.peds.size());
        else if (a[0] == "lastdose") StartLastDose(std::max(0, std::min(4, std::atoi(rest.c_str()))));
        else if (a[0] == "jc") JcCommand(a);
        else if (a[0] == "racecp") { if (g_race.phase == RP_RACING) { Vec3 c = RaceCp(g_race.cp); N(N_SET_ENTITY_COORDS, InAnyVehicle() ? MyVehicle() : Me(), c.x, c.y, c.z, 0, 0, 0, 0); } }   // jump to the next checkpoint (test)
        else if (a[0] == "racestat") {
            int count = 1, pos = MyRacePosition(&count);
            Log("racestat: phase %d %s host %d cp %d/%d finish %d pos %d/%d veh %d props %d coop kind %d status %d startsIn %lld", g_race.phase, g_race.def.name.c_str(), (int)g_race.host,
                g_race.cp, g_race.total, g_race.finishMs, pos, count, g_race.veh, (int)g_race.props.size(), g_coop.kind, g_coop.status, g_coop.startsIn);
        }
        else if (a[0] == "jobjoin") { CoopJoin((unsigned)std::strtoul(rest.c_str(), nullptr, 10)); }
        else if (a[0] == "intscan" && a.size() > 1) {   // intscan <interior id> [half-size]: floor heights inside that interior, on a 3 m grid
            const InteriorDef *d = FindInterior(a[1].c_str());
            if (d) {
                float half = a.size() > 2 ? F(2) : 24.f;
                int me = Me();
                Vec3 back = Pos(me); float bh = N<float>(N_GET_ENTITY_HEADING, me);
                int id = LoadInterior(*d);
                N(N_SET_ENTITY_COORDS, me, d->x, d->y, d->z + 1.f, 0, 0, 0, 0);
                N(N_FREEZE_ENTITY_POSITION, me, 1);
                for (int i = 0; id && i < 100 && !NB(N<int>(N_IS_INTERIOR_READY, id)); ++i) Wait(50);
                N(N_REQUEST_COLLISION_AT_COORD, d->x, d->y, d->z);
                Wait(2000);
                int found = 0;
                for (float dx = -half; dx <= half; dx += 3.f)
                    for (float dy = -half; dy <= half; dy += 3.f) {
                        float x = d->x + dx, y = d->y + dy;
                        for (float top = d->z + 12.f; top > d->z - 10.f;) {
                            float gz = GroundAt(x, y, top, -1000.f);
                            if (gz < d->z - 10.f) break;
                            if (N<int>(N_GET_INTERIOR_AT_COORDS, x, y, gz + 1.f) == id) { Log("intscan %s: %.1f %.1f %.2f", d->id, x, y, gz); ++found; }
                            top = gz - 1.0f;
                        }
                    }
                Log("intscan %s: interior %d ready %d, %d floor points", d->id, id, id ? (int)NB(N<int>(N_IS_INTERIOR_READY, id)) : 0, found);
                N(N_FREEZE_ENTITY_POSITION, me, 0);
                Teleport(back.x, back.y, back.z, bh);
            }
        }
        else if (a[0] == "groundat" && a.size() > 3) {   // groundat x y z: the ground just under that height (checking a job's points)
            float x = F(1), y = F(2), z = F(3);
            N(N_REQUEST_COLLISION_AT_COORD, x, y, z);
            float under = GroundAt(x, y, z + 3.f, -9999.f), top = GroundAt(x, y, 1000.f, -9999.f);
            Log("groundat %.1f %.1f %.1f: under %.2f top %.2f", x, y, z, under, top);
        }
        else if (a[0] == "probez" && a.size() > 2) {   // probez x y: ground and water height there (designing races)
            float x = F(1), y = F(2), wz = 0.f;
            N(N_REQUEST_COLLISION_AT_COORD, x, y, 0.f);
            float gz = GroundAt(x, y, 1000.f, -1000.f);
            bool water = NB(N<int>(N_GET_WATER_HEIGHT, x, y, 100.f, &wz));
            Log("probez %.1f %.1f: ground %.2f water %s %.2f", x, y, gz, water ? "yes" : "no", wz);
        }
        else if (a[0] == "holescan" && a.size() > 7) {   // holescan u0 v0 u1 v1 step ztop zmin: points of the MHC block (tower frame) with no ground, or ground below zmin
            float u0 = F(1), v0 = F(2), u1 = F(3), v1 = F(4), st = std::max(0.2f, F(5)), zt = F(6), zmin = F(7);
            float r = MHC_GARAGE[0][3] * 3.14159265f / 180.f, c = std::cos(r), s = std::sin(r);
            int n = 0, holes = 0;
            for (float v = v0; v <= v1; v += st) for (float u = u0; u <= u1; u += st) {
                float x = MHC_GARAGE[0][0] + u * c - v * s, y = MHC_GARAGE[0][1] + u * s + v * c;
                if (++n % 300 == 0) { N(N_REQUEST_COLLISION_AT_COORD, x, y, zt); Wait(0); }
                float gz = GroundAt(x, y, zt, -1000.f);
                if (gz < zmin && holes++ < 600) Log("hole %.1f %.1f %.2f", u, v, gz);
            }
            Log("holescan done: %d points, %d holes", n, holes);
        }
        else if (a[0] == "intsets" && a.size() > 4) {   // intsets x y z set1;set2;!set3: entity sets on the interior there (exploring)
            int id = N<int>(N_GET_INTERIOR_AT_COORDS, F(1), F(2), F(3));
            if (id) {
                N(N_PIN_INTERIOR_IN_MEMORY, id);
                int on = 0;
                for (auto &st : Split(a[4], ';')) {
                    if (st.empty()) continue;
                    if (st[0] == '!') { N(N_DEACTIVATE_INTERIOR_ENTITY_SET, id, st.c_str() + 1); continue; }
                    N(N_ACTIVATE_INTERIOR_ENTITY_SET, id, st.c_str());
                    on += NB(N<int>(N_IS_INTERIOR_ENTITY_SET_ACTIVE, id, st.c_str())) ? 1 : 0;
                }
                N(N_REFRESH_INTERIOR, id);
                Log("intsets %d: %d of the sets active", id, on);
            }
        }
        else if (a[0] == "forceroom" && a.size() > 2) {   // forceroom <interior> <room key hex>: put the player and the camera in that room (exploring)
            int id = std::atoi(a[1].c_str()); uint32_t key = (uint32_t)std::strtoul(a[2].c_str(), nullptr, 16);
            N(N_FORCE_ROOM_FOR_ENTITY, Me(), id, key);
            N(N_FORCE_ROOM_FOR_GAME_VIEWPORT, id, key);
            Log("forceroom %d 0x%08X: player interior %d room 0x%08X", id, key, N<int>(N_GET_INTERIOR_FROM_ENTITY, Me()), (unsigned)N<int>(N_GET_ROOM_KEY_FROM_ENTITY, Me()));
        }
        else if (a[0] == "intinfo") {   // intinfo [x y z]: the interior there (default: the player), and the player's room
            Vec3 p = a.size() > 3 ? V3(F(1), F(2), F(3)) : Pos(Me());
            int id = N<int>(N_GET_INTERIOR_AT_COORDS, p.x, p.y, p.z), mine = N<int>(N_GET_INTERIOR_FROM_ENTITY, Me());
            Log("intinfo at %.1f %.1f %.1f: interior %d valid %d ready %d | player interior %d room 0x%08X", p.x, p.y, p.z, id,
                id ? (int)NB(N<int>(N_IS_VALID_INTERIOR, id)) : 0, id ? (int)NB(N<int>(N_IS_INTERIOR_READY, id)) : 0, mine, (unsigned)N<int>(N_GET_ROOM_KEY_FROM_ENTITY, Me()));
        }
        else if (a[0] == "intinfo2" && a.size() > 4) {   // intinfo2 x y z archetype: the interior of that type there, pinned; where it is and its state
            int id = N<int>(N_GET_INTERIOR_AT_COORDS_WITH_TYPE, F(1), F(2), F(3), a[4].c_str());
            if (id) N(N_PIN_INTERIOR_IN_MEMORY, id);
            Wait(3000);
            Vec3 at{}; uint32_t nh = 0;
            if (id) N(N_GET_INTERIOR_LOCATION_AND_NAMEHASH, id, &at, &nh);
            Log("intinfo2 %s: interior %d valid %d ready %d disabled %d at %.2f %.2f %.2f name 0x%08X (want 0x%08X)", a[4].c_str(), id,
                id ? (int)NB(N<int>(N_IS_VALID_INTERIOR, id)) : 0, id ? (int)NB(N<int>(N_IS_INTERIOR_READY, id)) : 0, id ? (int)NB(N<int>(N_IS_INTERIOR_DISABLED, id)) : 0,
                at.x, at.y, at.z, nh, Joaat(a[4].c_str()));
        }
        else if (a[0] == "anim" && a.size() > 2) {   // anim <dict> <clip> [flags] [x y z heading]: the player plays it (there, if given); anim stop
            int me = Me();
            if (LoadAnimDict(a[1].c_str())) {
                if (a.size() > 7) N(N_TASK_PLAY_ANIM_ADVANCED, me, a[1].c_str(), a[2].c_str(), F(4), F(5), F(6), 0.f, 0.f, F(7), 8.f, -8.f, -1, a.size() > 3 ? (int)F(3) : 0, 0.f, 2, 0);
                else N(N_TASK_PLAY_ANIM, me, a[1].c_str(), a[2].c_str(), 8.f, -8.f, -1, a.size() > 3 ? (int)F(3) : 0, 0.f, 0, 0, 0);
            }
            Wait(300);
            Log("anim %s %s: loaded %d playing %d", a[1].c_str(), a[2].c_str(), NB(N<int>(N_HAS_ANIM_DICT_LOADED, a[1].c_str())) ? 1 : 0, NB(N<int>(N_IS_ENTITY_PLAYING_ANIM, me, a[1].c_str(), a[2].c_str(), 3)) ? 1 : 0);
        }
        else if (a[0] == "awvipfit" && a.size() > 2) { g_vip.fit = (int)F(1); g_vip.full = (int)F(2); Log("awvipfit %d %d", g_vip.fit, g_vip.full); }   // the wheel on the VIP box's screen: fit 0|1 LARGE_RT|2 SUPER_LARGE_RT, full 0|1
        else if (a[0] == "awvip") {   // awvip [go]: Arena War's VIP box (MLO xs_arena_vip, IPL xs_arena_interior_vip), its room and its roulette screen
            if (!NB(N<int>(N_IS_IPL_ACTIVE, "xs_arena_interior_vip"))) N(N_REQUEST_IPL, "xs_arena_interior_vip");
            Wait(500);
            int id = N<int>(N_GET_INTERIOR_AT_COORDS_WITH_TYPE, 2799.5f, -3930.5f, 182.2f, "xs_arena_vip");
            if (id) { N(N_PIN_INTERIOR_IN_MEMORY, id); for (int k = 0; k < 100 && !NB(N<int>(N_IS_INTERIOR_READY, id)); ++k) Wait(50); }
            Vec3 w = id ? N<Vec3>(N_GET_OFFSET_FROM_INTERIOR_IN_WORLD_COORDS, id, -3.54f, 0.19f, 1.24f) : V3(0, 0, 0);
            Vec3 o0 = id ? N<Vec3>(N_GET_OFFSET_FROM_INTERIOR_IN_WORLD_COORDS, id, 0.f, 0.f, 0.f) : V3(0, 0, 0), ox = id ? N<Vec3>(N_GET_OFFSET_FROM_INTERIOR_IN_WORLD_COORDS, id, 1.f, 0.f, 0.f) : V3(0, 0, 0);
            Log("awvip: ipl %d interior %d ready %d, origin %.2f %.2f %.2f, local x axis %.2f %.2f, roulette point %.2f %.2f %.2f", NB(N<int>(N_IS_IPL_ACTIVE, "xs_arena_interior_vip")) ? 1 : 0, id,
                id ? (int)NB(N<int>(N_IS_INTERIOR_READY, id)) : 0, o0.x, o0.y, o0.z, ox.x - o0.x, ox.y - o0.y, w.x, w.y, w.z);
            if (a.size() > 1 && a[1] == "go" && id) {
                int me = Me();
                N(N_SET_ENTITY_COORDS, me, w.x + (ox.x - o0.x) * 1.5f, w.y + (ox.y - o0.y) * 1.5f, w.z - 1.f, 0, 0, 0, 0);
                for (int k = 0; k < 60; ++k) Wait(50);
                Log("awvip go: player interior %d room 0x%08X at %.2f %.2f %.2f", N<int>(N_GET_INTERIOR_FROM_ENTITY, me), (unsigned)N<int>(N_GET_ROOM_KEY_FROM_ENTITY, me), Pos(me).x, Pos(me).y, Pos(me).z);
            }
            int ob = id ? N<int>(N_GET_CLOSEST_OBJECT_OF_TYPE, w.x, w.y, w.z, 6.f, Joaat("xs_prop_arena_roulette"), 0, 0, 0) : 0;
            if (Exists(ob)) {
                Vec3 p = Pos(ob), f = N<Vec3>(N_GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS, ob, 0.f, 1.f, 0.f), mn{}, mx{};
                N(N_GET_MODEL_DIMENSIONS, Joaat("xs_prop_arena_roulette"), &mn, &mx);
                Log("awvip: roulette object %d at %.2f %.2f %.2f heading %.1f forward %.2f %.2f %.2f, size %.2f %.2f %.2f to %.2f %.2f %.2f", ob, p.x, p.y, p.z,
                    N<float>(N_GET_ENTITY_HEADING, ob), f.x - p.x, f.y - p.y, f.z - p.z, mn.x, mn.y, mn.z, mx.x, mx.y, mx.z);
            } else Log("awvip: no roulette object near the point");
        }
        else if (a[0] == "app" && a.size() > 1) {   // app securo|datanet: open the business computer (test)
            if (a[1] == "securo") BizOpenSecuroServ(FindProp("Mile High Club Office"));
            else BizOpenDataNet(FindProp("Mile High Data Center"));
        }
        else if (a[0] == "dims") {   // dims <model>...: bounding box
            for (size_t k = 1; k < a.size(); ++k) {
                Vec3 mn{}, mx{};
                N(N_GET_MODEL_DIMENSIONS, Joaat(a[k].c_str()), &mn, &mx);
                Log("dims %s: %.2f %.2f %.2f .. %.2f %.2f %.2f", a[k].c_str(), mn.x, mn.y, mn.z, mx.x, mx.y, mx.z);
            }
        }
        else if (a[0] == "txd") {   // txd <dict>...: can a texture dictionary stream
            for (size_t k = 1; k < a.size(); ++k) {
                N(N_REQUEST_STREAMED_TEXTURE_DICT, a[k].c_str(), 0);
                int t0 = Now(); while (!NB(N<int>(N_HAS_STREAMED_TEXTURE_DICT_LOADED, a[k].c_str())) && Now() - t0 < 4000) Wait(0);
                Log("txd %s: loaded %d", a[k].c_str(), (int)NB(N<int>(N_HAS_STREAMED_TEXTURE_DICT_LOADED, a[k].c_str())));
            }
        }
        else if (a[0] == "mdl") {   // mdl <model>...: is it registered (an archetype), can it load
            for (size_t k = 1; k < a.size(); ++k) {
                uint32_t h = Joaat(a[k].c_str());
                bool cd = NB(N<int>(N_IS_MODEL_IN_CDIMAGE, h)), valid = NB(N<int>(N_IS_MODEL_VALID, h));
                if (cd) { N(N_REQUEST_MODEL, h); int t0 = Now(); while (!NB(N<int>(N_HAS_MODEL_LOADED, h)) && Now() - t0 < 4000) Wait(0); }
                Log("mdl %s: cdimage %d valid %d loaded %d", a[k].c_str(), cd, valid, (int)NB(N<int>(N_HAS_MODEL_LOADED, h)));
            }
        }
        else if (a[0] == "iplreq") { N(N_REQUEST_IPL, rest.c_str()); Wait(1000); Log("ipl %s active=%d", rest.c_str(), N<int>(N_IS_IPL_ACTIVE, rest.c_str())); }
        else if (a[0] == "tpx") { N(N_SET_ENTITY_COORDS, Me(), F(1), F(2), F(3), 0, 0, 0, 0); N(N_SET_ENTITY_HEADING, Me(), F(4)); }   // exact, no ground snap (interiors)
        else if (a[0] == "spvreq") { for (int k = 0; k < SPV_COUNT; ++k) if (rest == SPV[k].key) SpvRequest(k); }
        else if (a[0] == "spvout") SpvExit();
        else if (a[0] == "scr") Log("scr %s: %d threads", rest.c_str(), N<int>(N_GET_NUMBER_OF_THREADS_RUNNING_THE_SCRIPT_WITH_THIS_HASH, Joaat(rest.c_str())));
        else if (a[0] == "turret") TurretStart(rest == "Terrorbyte" ? SPV_TERRORBYTE : SPV_AVENGER);
        else if (a[0] == "drone") DroneStart();
        else if (a[0] == "remoteoff") { TurretStop(); DroneStop(); }
        else if (a[0] == "probe" && a.size() > 2) {   // probe <model> <bone|weapon>...: bone indices / weapon validity
            uint32_t m = Joaat(a[1].c_str());
            int v = 0;
            if (LoadModel(m)) { Vec3 p = Pos(Me()); v = N<int>(N_CREATE_VEHICLE, m, p.x + 15.f, p.y, p.z + 1.f, 0.f, 0, 0, 0); }
            for (size_t i = 2; i < a.size(); ++i) {
                if (a[i].rfind("VEHICLE_WEAPON_", 0) == 0 || a[i].rfind("WEAPON_", 0) == 0) Log("probe weapon %s: valid %d", a[i].c_str(), N<int>(N_IS_WEAPON_VALID, Joaat(a[i].c_str())));
                else if (v) { int b = N<int>(N_GET_ENTITY_BONE_INDEX_BY_NAME, v, a[i].c_str()); Vec3 w = b >= 0 ? N<Vec3>(N_GET_WORLD_POSITION_OF_ENTITY_BONE, v, b) : Vec3{}; Vec3 o = b >= 0 ? N<Vec3>(N_GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS, v, w.x, w.y, w.z) : Vec3{}; Log("probe bone %s: %d at offset %.2f %.2f %.2f", a[i].c_str(), b, o.x, o.y, o.z); }
            }
            if (v) { N(N_SET_ENTITY_AS_MISSION_ENTITY, v, 1, 1); N(N_DELETE_VEHICLE, &v); }
        }
        else if (a[0] == "seats") {   // seats <model>: spawn it nearby, log its seats (turret seats) and weapons
            uint32_t m = Joaat(rest.c_str());
            if (LoadModel(m)) {
                Vec3 p = Pos(Me());
                int v = N<int>(N_CREATE_VEHICLE, m, p.x + 15.f, p.y, p.z + 1.f, 0.f, 0, 0, 0);
                int n = N<int>(N_GET_VEHICLE_MODEL_NUMBER_OF_SEATS, m);
                std::string seats;
                for (int i = -1; i < n - 1; ++i) seats += std::to_string(i) + (NB(N<int>(N_IS_TURRET_SEAT, v, i)) ? "T " : " ");
                Log("seats %s: %d seats: %s (vehicle %d)", rest.c_str(), n, seats.c_str(), v);
                N(N_SET_ENTITY_AS_MISSION_ENTITY, v, 1, 1); N(N_DELETE_VEHICLE, &v);
            }
        }
        else if (a[0] == "inthead") {   // inthead x y z: the interior there, its position and heading
            int id = N<int>(N_GET_INTERIOR_AT_COORDS, F(1), F(2), F(3));
            Vec3 pos{}; uint32_t name = 0;
            if (id) N(N_GET_INTERIOR_LOCATION_AND_NAMEHASH, id, &pos, &name);
            Log("inthead: interior %d at %.3f %.3f %.3f heading %.3f name %08X", id, pos.x, pos.y, pos.z, id ? N<float>(N_GET_INTERIOR_HEADING, id) : 0.f, name);
        }
        else if (a[0] == "objat" && a.size() > 5) {   // objat <model> x y z heading: a test object (objclear removes them)
            static std::vector<int> objs;
            uint32_t m = Joaat(a[1].c_str());
            if (LoadModel(m)) { int o = N<int>(N_CREATE_OBJECT_NO_OFFSET, m, F(2), F(3), F(4), 0, 0, 0, 0); N(N_SET_ENTITY_HEADING, o, F(5)); N(N_FREEZE_ENTITY_POSITION, o, 1); objs.push_back(o); Log("objat %s -> %d", a[1].c_str(), o); }
            else Log("objat %s: model not found", a[1].c_str());
            g_testObjs = &objs;
        }
        else if (a[0] == "camat" && a.size() > 6) {   // camat x y z tx ty tz [fov]: a camera there looking at that point; objclear takes it away (test: screenshots)
            if (!g_testCam) g_testCam = N<int>(N_CREATE_CAM, "DEFAULT_SCRIPTED_CAMERA", 1);
            N(N_SET_CAM_COORD, g_testCam, F(1), F(2), F(3));
            N(N_POINT_CAM_AT_COORD, g_testCam, F(4), F(5), F(6));
            N(N_SET_CAM_FOV, g_testCam, a.size() > 7 ? F(7) : 50.f);
            N(N_SET_CAM_ACTIVE, g_testCam, 1); N(N_RENDER_SCRIPT_CAMS, 1, 0, 0, 1, 0, 0);
        }
        else if (a[0] == "awprops" && a.size() > 1) {   // awprops <model>...: those props in a row 16 m ahead of you, on your level, their sizes logged; objclear removes them (test)
            static std::vector<int> objs;
            Vec3 p = Pos(Me()); float h = N<float>(N_GET_ENTITY_HEADING, Me()) * 0.0174533f;
            float fx = -std::sin(h), fy = std::cos(h), rx = std::cos(h), ry = std::sin(h);
            int n = (int)a.size() - 1;
            for (int k = 0; k < n; ++k) {
                uint32_t m = Joaat(a[(size_t)k + 1].c_str());
                if (!LoadModel(m)) { Log("awprops %s: model not found", a[(size_t)k + 1].c_str()); continue; }
                Vec3 mn{}, mx{};
                N(N_GET_MODEL_DIMENSIONS, m, &mn, &mx);
                float off = ((float)k - (float)(n - 1) / 2.f) * 9.f;
                float x = p.x + fx * 16.f + rx * off, y = p.y + fy * 16.f + ry * off, z = p.z - 0.6f - mn.z;
                int o = N<int>(N_CREATE_OBJECT_NO_OFFSET, m, x, y, z, 0, 0, 0, 0);
                N(N_SET_ENTITY_HEADING, o, N<float>(N_GET_ENTITY_HEADING, Me()) + 180.f); N(N_FREEZE_ENTITY_POSITION, o, 1);
                objs.push_back(o);
                Log("awprops %s -> %d at %.1f %.1f %.1f: %.2f %.2f %.2f .. %.2f %.2f %.2f", a[(size_t)k + 1].c_str(), o, x, y, z, mn.x, mn.y, mn.z, mx.x, mx.y, mx.z);
            }
            g_testObjs = &objs;
            // a camera behind and above you looking at the row (objclear takes it away)
            if (!g_testCam) g_testCam = N<int>(N_CREATE_CAM, "DEFAULT_SCRIPTED_CAMERA", 1);
            int cam = g_testCam;
            N(N_SET_CAM_COORD, cam, p.x - fx * 30.f, p.y - fy * 30.f, p.z + 16.f);
            N(N_POINT_CAM_AT_COORD, cam, p.x + fx * 16.f, p.y + fy * 16.f, p.z + 9.f);
            N(N_SET_CAM_FOV, cam, 62.f);
            N(N_SET_CAM_ACTIVE, cam, 1); N(N_RENDER_SCRIPT_CAMS, 1, 0, 0, 1, 0, 0);
        }
        else if (a[0] == "objclear") { if (g_testCam) { N(N_RENDER_SCRIPT_CAMS, 0, 0, 0, 1, 0, 0); } if (g_testObjs) { for (int &o : *g_testObjs) N(N_DELETE_OBJECT, &o); g_testObjs->clear(); } }
        else if (a[0] == "yachtcfg" && a.size() > 1) { g_cust[YACHT_CFG] = (int)F(1); if (a.size() > 2) g_cust[YACHT_SPOT] = (int)F(2); else if (!g_cust.count(YACHT_SPOT)) g_cust[YACHT_SPOT] = YachtNearestSpot(); YachtUnload(); Save(); }   // test (delyacht undoes it)
        else if (a[0] == "delyacht") { YachtUnload(); g_cust.erase(YACHT_CFG); g_cust.erase(YACHT_SPOT); g_yachtName.clear(); g_yBlipSpot = -1; RemoveBlip(g_yBlip); Save(); Log("delyacht"); }
        else if (a[0] == "yachtgo") YachtTravel();
        else if (a[0] == "balreq") { g_balNextAt = 0; BallisticRequest(); }
        else if (a[0] == "balon") BallisticOn();
        else if (a[0] == "baloff") BallisticOff(false);
        else if (a[0] == "spvcfg" && a.size() > 2) { for (int k = 0; k < SPV_COUNT; ++k) if (a[1] == SPV[k].key) g_cust[SpvKey(k)] = (int)F(2); Log("spvcfg %s %d", a[1].c_str(), (int)F(2)); }   // test layouts (undo with delspv)
        else if (a[0] == "spvin") { for (int k = 0; k < SPV_COUNT; ++k) if (rest == SPV[k].key) SpvEnter(k); }   // spvin <key>: walk into it as configured
        else if (a[0] == "org" && a.size() > 1) OrgTest(a);   // org vip|mc|leave|state|solo 1|work <name>|chal <n>|menu <id>|hire (test)
        else if (a[0] == "darnell") {   // darnell open | file <0-3> | preps <mask> | go <file> <mission 0-3> (test)
            if (a.size() > 1 && a[1] == "open") BizOpenDarnell(-2);
            else if (a.size() > 2 && a[1] == "file") { g_cust[DaKey("File")] = (int)F(2) + 1; g_cust[DaKey("Preps")] = 0; }
            else if (a.size() > 2 && a[1] == "preps") g_cust[DaKey("Preps")] = (int)F(2);
            else if (a.size() > 3 && a[1] == "go") DarnellMission((int)F(2), (int)F(3));
        }
        else if (a[0] == "venture" && a.size() > 1) {   // venture salvage|bounty|sabotage: that business job from the first such property (test)
            int t = a[1] == "salvage" ? T_SALVAGE : a[1] == "bounty" ? T_BAIL : T_GARMENT, pi = -1;
            for (int i = 0; i < NPROPS && pi < 0; ++i) if (PROPS[i].type == t) pi = i;
            if (pi >= 0) { if (t == T_SALVAGE) SalvageRobbery(pi); else if (t == T_BAIL) BountyTarget(pi); else SabotageJob(pi); }
        }
        else if (a[0] == "spawnprop") { int i = FindProp(rest); if (i >= 0 && Owns(PROPS[i].name)) { g_spawnProp = PROPS[i].name; g_homeSentProp = -2; Save(); RefreshPropertyBlips(); } Log("spawnprop %s -> %d", rest.c_str(), i); }   // spawnprop <name>: the spawn location (test)
        else if (a[0] == "buyprop") { int i = FindProp(rest); if (i >= 0 && !Owns(PROPS[i].name)) { g_props.push_back(PROPS[i].name); Save(); RefreshPropertyBlips(); } Log("buyprop %s -> %d", rest.c_str(), i); }
        else if (a[0] == "props") { for (int i = 0; i < NPROPS; ++i) if (PROPS[i].ob >= 0) { const OBuilding &b = *BldAt(PROPS[i].ob); Log("prop %d %s type %d ob %d (id %d) walk %.2f %.2f %.2f cars %d int %s", i, PROPS[i].name, PROPS[i].type, PROPS[i].ob, b.id, b.e[0].mx, b.e[0].my, b.e[0].mz, GarageSlots(i), PROPS[i].interior); } }
        else if (a[0] == "door") {   // stand in the exit area at the front door of the current GTA Online interior
            Vec3 pa, pb; float h;
            if (g_inside >= 0 && OnlinePoint(g_inside, 1, pa, h) && OnlinePoint(g_inside, 2, pb, h)) {
                Vec3 m = V3((pa.x + pb.x) * 0.5f, (pa.y + pb.y) * 0.5f, std::min(pa.z, pb.z) + 0.2f);
                N(N_SET_ENTITY_COORDS, Me(), m.x, m.y, m.z, 0, 0, 0, 0);
                Wait(500);
                Log("door: area %.2f %.2f %.2f - %.2f %.2f %.2f, in area %d", pa.x, pa.y, pa.z, pb.x, pb.y, pb.z, InOnlineExitArea(g_inside, Me()) ? 1 : 0);
            } else Log("door: not inside a GTA Online interior");
        }
        else if (a[0] == "leave") { if (g_inside >= 0) ExitProperty(); }
        else if (a[0] == "doorwhy") {   // why the front door prompt does or does not show (test)
            Vec3 da; float dh;
            Log("doorwhy: inside %d (%s) freemode %d onFoot %d menu %d actBusy %d garProp %d onlineDoor %d inArea %d propTicks %u, last %u ms ago; hud hidden %d radar hidden %d control on %d E enabled %d help shown %d",
                g_inside, g_inside >= 0 ? PROPS[g_inside].name : "-", (int)Freemode(), (int)!InAnyVehicle(), (int)g_menuOpen, (int)AptActBusy(), g_garProp,
                g_inside >= 0 ? (int)OnlinePoint(g_inside, 1, da, dh) : -1, g_inside >= 0 ? (int)InOnlineExitArea(g_inside, Me()) : -1, g_propTicks, (unsigned)Now() - g_propTickAt,
                (int)NB(N<int>(N_IS_HUD_HIDDEN)), (int)NB(N<int>(N_IS_RADAR_HIDDEN)), (int)NB(N<int>(N_IS_PLAYER_CONTROL_ON, N<int>(N_PLAYER_ID))),
                (int)NB(N<int>(N_IS_CONTROL_ENABLED, 0, 51)), (int)NB(N<int>(N_IS_HELP_MESSAGE_BEING_DISPLAYED)));
        }
        else if (a[0] == "aptact" && a.size() > 1) AptActCommand(a[1]);   // aptact <T|C|B|W|S|D|P>: the apartment activity (test)
        else if (a[0] == "outfitclear" && a.size() > 1) { int i = std::atoi(a[1].c_str()) - 1; if (i >= 0 && i < 6) { g_outfit[i].clear(); Save(); } }   // a wardrobe slot (1-6) back to empty (tests)
        else if (a[0] == "seatpose" && a.size() > 2) { g_seatFwd = (float)std::atof(a[1].c_str()); g_seatUp = (float)std::atof(a[2].c_str()); if (a.size() > 3) g_seatScen = a[3]; }
        else if (a[0] == "bedpose" && a.size() > 3) { g_bedAlong = (float)std::atof(a[1].c_str()); g_bedUp = (float)std::atof(a[2].c_str()); g_bedTurn = (float)std::atof(a[3].c_str()); }
        else if (a[0] == "garexit") { if (g_garProp >= 0) LeaveGarageOnFoot(false); }
        else if (a[0] == "meta") {   // meta <map> <from> [to]: GTA Online interior template points (metadata)
            int map = std::atoi(a[1].c_str()), from = std::atoi(a[2].c_str()), to = a.size() > 3 ? std::atoi(a[3].c_str()) : from;
            for (int id = from; id <= to; ++id) {
                struct { float x, p0, y, p1, z, p2; } pos = {}, rot = {};
                int ok = N<int>(N_GET_BASE_ELEMENT_LOCATION_FROM_METADATA_BLOCK, &pos, &rot, id, map);
                Log("meta map %d point %d: ok %d pos %.4f %.4f %.4f rot %.2f %.2f %.2f", map, id, ok, pos.x, pos.y, pos.z, rot.x, rot.y, rot.z);
            }
        }
        else if (a[0] == "testint") {   // testint [from] [count]: every Online interior: loaded, standing on a floor
            int from = a.size() > 1 ? std::atoi(a[1].c_str()) : 0, cnt = a.size() > 2 ? std::atoi(a[2].c_str()) : 999, done = 0;
            for (int i = from; i < NPROPS && done < cnt; ++i) {
                if (PROPS[i].ob < 0) continue;
                const InteriorDef *d = PropInterior(i);
                if (!d) continue;
                ++done;
                InteriorDef cd = *d;
                TeleportInside(cd);
                Wait(1200);
                Vec3 p = Pos(Me());
                int in = N<int>(N_GET_INTERIOR_FROM_ENTITY, Me());
                float gz = GroundAt(p.x, p.y, p.z + 1.f, -1000.f);
                Log("testint %d %s: interior %d, at %.2f %.2f %.2f (target z %.2f, ground %.2f) %s", i, PROPS[i].name, in, p.x, p.y, p.z, d->z, gz,
                    in && std::fabs(p.z - 1.f - gz) < 1.5f && std::fabs(p.z - d->z) < 4.f ? "OK" : "CHECK");
                N(N_DO_SCREEN_FADE_IN, 200);
            }
        }
        else if (a[0] == "testents") {   // testents [from] [count]: every Online entrance marker is on walkable ground
            int from = a.size() > 1 ? std::atoi(a[1].c_str()) : 0, cnt = a.size() > 2 ? std::atoi(a[2].c_str()) : 999;
            for (int bi = from; bi < NO_BUILDINGS && bi < from + cnt; ++bi) {
                const OBuilding &b = O_BUILDINGS[bi];
                for (int k = 0; k < b.ne; ++k) {
                    const OEntrance &e = b.e[k];
                    N(N_SET_ENTITY_COORDS, Me(), e.mx, e.my, e.mz + 1.0f, 0, 0, 0, 0);
                    N(N_REQUEST_COLLISION_AT_COORD, e.mx, e.my, e.mz);
                    for (int w = 0; w < 30 && !NB(N<int>(N_HAS_COLLISION_LOADED_AROUND_ENTITY, Me())); ++w) Wait(100);
                    Wait(400);
                    float gz = GroundAt(e.mx, e.my, e.mz + 1.5f, -1000.f);
                    Log("testents building %d entrance %d kind %d: marker %.2f %.2f %.2f ground %.2f %s", b.id, k, e.kind, e.mx, e.my, e.mz, gz, std::fabs(gz - e.mz) < 0.6f ? "OK" : "CHECK");
                }
            }
        }
        else if (a[0] == "entrance") {   // entrance [garage] <property>: stand on GTA Online's marker
            bool gar = rest.rfind("garage ", 0) == 0;
            int i = FindProp(gar ? rest.substr(7) : rest);
            const OEntrance *e = EntranceOf(BuildingOf(i), gar ? 2 : 1);
            if (e) TeleportExact(e->mx, e->my, e->mz, e->mh);
            Log("entrance %s -> %d", rest.c_str(), i);
        }
        else if (a[0] == "goto") { int i = FindProp(rest); if (i >= 0) GoToProperty(i); }
        else if (a[0] == "garage") { int i = FindProp(rest); if (i >= 0) EnterGarage(i, 0); }
        else if (a[0] == "mpmap") ApplyOnlineMap(true);
        else if (a[0] == "mapstate") {   // the story save's building states and every part that is not as Online wants it
            std::string st; for (const MapState &m : MAP_STATES) if (uint64_t *g = GlobalPtr(BLD_STORY + m.id)) if ((int)*g) st += " " + std::to_string(m.id) + "=" + std::to_string((int)*g);
            Log("mapstate: online %d, story save:%s", (int)g_mapOnline, st.c_str());
            for (const MapWant &w : g_mapWant) if (PartOn(w.part.c_str()) != w.on) Log("mapstate: %s should be %s", w.part.c_str(), w.on ? "on" : "off");
        }
        else if (a[0] == "time") N(N_SET_CLOCK_TIME, (int)F(1), 0, 0);
        else if (a[0] == "camh") N(N_SET_GAMEPLAY_CAM_RELATIVE_HEADING, F(1));
        else if (a[0] == "pitch") N(N_SET_GAMEPLAY_CAM_RELATIVE_PITCH, F(1), 1.0f);
        else if (a[0] == "threads") {   // the scripts running now
            std::string l; N(N_SCRIPT_THREAD_ITERATOR_RESET);
            for (int i = 0, t; i < 200 && (t = N<int>(N_SCRIPT_THREAD_ITERATOR_GET_NEXT_THREAD_ID)); ++i) { const char *n = N<const char *>(N_GET_NAME_OF_SCRIPT_WITH_THIS_ID, t); l += std::string(n ? n : "?") + " "; }
            Log("threads: %s", l.c_str());
        }
        else if (a[0] == "padlog") g_padLog = F(1) > 0;
        else if (a[0] == "heading") N(N_SET_ENTITY_HEADING, Me(), F(1));
        else if (a[0] == "car") { uint32_t m = Joaat(rest.c_str()); if (LoadModel(m)) { Vec3 p = Pos(Me()); int v = N<int>(N_CREATE_VEHICLE, m, p.x, p.y, p.z, N<float>(N_GET_ENTITY_HEADING, Me()), 0, 0, 0); N(N_SET_PED_INTO_VEHICLE, Me(), v, -1); } }
        else if (a[0] == "park") { int i = FindProp(rest); if (i >= 0 && InAnyVehicle()) EnterGarage(i, MyVehicle()); }
        else if (a[0] == "vmod" && InAnyVehicle()) { ApplyVehicle(MyVehicle(), rest); Log("vmod -> %s", CaptureVehicle(MyVehicle()).c_str()); }
        else if (a[0] == "cap" && InAnyVehicle()) Log("cap %s %s", ModelNameOf(MyVehicle()).c_str(), CaptureVehicle(MyVehicle()).c_str());
        else if (a[0] == "garinfo") { Log("garage prop %d, %d saved vehicles", g_garProp, (int)g_garage.size()); for (int k = 0; k < 10; ++k) if (g_garCar[k]) Log(" slot %d: %s %s", k, g_garage[g_garIdx[k]].model.c_str(), CaptureVehicle(g_garCar[k]).c_str()); }
        else if (a[0] == "driveout") { int k = (int)F(1); if (g_garProp >= 0 && g_garCar[k]) { N(N_SET_PED_INTO_VEHICLE, Me(), g_garCar[k], -1); Wait(300); DriveOut(k); Wait(1500); Vec3 p = Pos(Me()); Log("drove out at %.1f %.1f %.1f, in vehicle %d: %s", p.x, p.y, p.z, InAnyVehicle() ? 1 : 0, InAnyVehicle() ? CaptureVehicle(MyVehicle()).c_str() : "-"); } }
        else if (a[0] == "inside") { const InteriorDef *d = FindInterior(rest.c_str()); if (d) { TeleportInside(*d); Vec3 p = Pos(Me()); int id = N<int>(N_GET_INTERIOR_AT_COORDS, p.x, p.y, p.z); Log("inside %s: at %.2f %.2f %.2f interior %d", d->id, p.x, p.y, p.z, id); } }
        else if (a[0] == "casino") { const InteriorDef *d = FindInterior("casino"); if (d) TeleportInside(*d); }
        else if (a[0] == "fpscap") g_testFps = a.size() > 1 ? std::atoi(a[1].c_str()) : 0;
        else if (a[0] == "boom") { Vec3 q = N<Vec3>(N_GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS, Me(), F(1), F(2), 0.f); N(N_ADD_EXPLOSION, q.x, q.y, q.z, a.size() > 3 ? (int)F(3) : 4, 1.f, 1, 0, 0.5f, 0); }   // boom <x> <y> [type]: in front of you
        else if (a[0] == "wheel") { long long keep = g_wheelNext; g_wheelNext = 0; SpinWheel(); g_wheelNext = keep; }
        else if (a[0] == "board") {   // a sample results board for 8 s
            std::vector<JobBoardRow> rows(4); auto ps = PlayersHere();
            rows[0].me = true; rows[0].cells = {"1st   You", "12", "3", "4.00", "$12,500"};
            for (int i = 1; i < 4; ++i) rows[i].cells = {std::to_string(i + 1) + "th   " + (i <= (int)ps.size() ? ps[i - 1].second : "Player " + std::to_string(i + 1)), "7", "5", "1.40", "$6,250"};
            for (int t0 = Now(); Now() - t0 < 8000;) { JobBoard("Deathmatch: Vespucci Beach", "10 minutes", JB_VERSUS, {{"POSITION", 0.f}, {"KILLS", 0.55f}, {"DEATHS", 0.67f}, {"K/D RATIO", 0.79f}, {"CASH", 0.91f}}, rows, 4); Wait(0); }
        }
        else if (a[0] == "casreel") g_ctCal = (int)F(1);
        else if (a[0] == "chips") { g_chips = (int)F(1); Save(); }
        else if (a[0] == "wheelreset") { g_wheelNext = 0; Save(); }
        else if (a[0] == "water") { float h = 0.f; int r = N<int>(N_GET_WATER_HEIGHT, F(1), F(2), F(3), &h); Log("water at %.1f %.1f: %d height %.2f", F(1), F(2), r, h); }
        else if (a[0] == "vehdmg" && a.size() > 1) {   // vehdmg <engine> [body]: the healths of the car you are in (does the game draw its smoke?)
            int v = InAnyVehicle() ? MyVehicle() : 0;
            if (v) {
                N(N_SET_VEHICLE_ENGINE_HEALTH, v, F(1)); if (a.size() > 2) N(N_SET_VEHICLE_BODY_HEALTH, v, F(2));
                Log("vehdmg: engine %.0f body %.0f running %d", N<float>(N_GET_VEHICLE_ENGINE_HEALTH, v), N<float>(N_GET_VEHICLE_BODY_HEALTH, v), NB(N<int>(N_GET_IS_VEHICLE_ENGINE_RUNNING, v)) ? 1 : 0);
            }
        }
        else if (a[0] == "stw" && a.size() > 1) {   // stw style <type> <segments> <spectator 0|1> | seg <i> <type> <value> | spin <target> <fullSpins> <duration> <pause> | label <text> | call <method> [int...] | off: Arena War's wheel movie (finding its arguments)
            if (a[1] == "off") { if (g_stw) N(N_SET_SCALEFORM_MOVIE_AS_NO_LONGER_NEEDED, &g_stw); g_stw = 0; g_stwUntil = 0; g_stwRtOn = false; }
            else if (a[1] == "rtmode" && a.size() > 2) g_stwRtFull = (int)F(2);
            else if (a[1] == "large" && a.size() > 2 && g_stw) { int k = (int)F(2); N(N_SET_SCALEFORM_MOVIE_TO_USE_LARGE_RT, g_stw, k == 1 ? 1 : 0); N(N_SET_SCALEFORM_MOVIE_TO_USE_SUPER_LARGE_RT, g_stw, k == 2 ? 1 : 0); }
            else if (a[1] == "rtrel" && a.size() > 2) { if (NB(N<int>(N_IS_NAMED_RENDERTARGET_REGISTERED, a[2].c_str()))) N(N_RELEASE_NAMED_RENDERTARGET, a[2].c_str()); }
            else if (a[1] == "rt" && a.size() > 2) {   // stw rt <name> [model] | stw rt off
                if (a[2] == "off") g_stwRtOn = false;   // (render ids are any int, negative ones too)
                else {
                    uint32_t m = Joaat(a.size() > 3 ? a[3].c_str() : "xs_prop_arena_roulette");
                    if (!NB(N<int>(N_IS_NAMED_RENDERTARGET_REGISTERED, a[2].c_str()))) N(N_REGISTER_NAMED_RENDERTARGET, a[2].c_str(), 0);
                    if (!NB(N<int>(N_IS_NAMED_RENDERTARGET_LINKED, m))) N(N_LINK_NAMED_RENDERTARGET, m);
                    g_stwRt = N<int>(N_GET_NAMED_RENDERTARGET_RENDER_ID, a[2].c_str()); g_stwRtOn = true;
                    Log("stw rt %s: registered %d linked %d id %d", a[2].c_str(), NB(N<int>(N_IS_NAMED_RENDERTARGET_REGISTERED, a[2].c_str())) ? 1 : 0, NB(N<int>(N_IS_NAMED_RENDERTARGET_LINKED, m)) ? 1 : 0, g_stwRt);
                }
            }
            else {
                if (!g_stw) { g_stw = N<int>(N_REQUEST_SCALEFORM_MOVIE, "SPIN_THE_WHEEL"); for (int k = 0; k < 200 && !NB(N<int>(N_HAS_SCALEFORM_MOVIE_LOADED, g_stw)); ++k) Wait(20); }
                g_stwUntil = Now() + 120000;
                if (a[1] == "style" && a.size() > 4) { N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, g_stw, "SET_WHEEL_STYLE"); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, (int)F(2)); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, (int)F(3)); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_BOOL, (int)F(4)); N(N_END_SCALEFORM_MOVIE_METHOD); }
                else if (a[1] == "seg" && a.size() > 4) { N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, g_stw, "SET_SEGMENT"); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, (int)F(2)); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, (int)F(3)); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, (int)F(4)); N(N_END_SCALEFORM_MOVIE_METHOD); }
                else if (a[1] == "spin" && a.size() > 5) { N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, g_stw, "SPIN_WHEEL"); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, (int)F(2)); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, (int)F(3)); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_FLOAT, F(4)); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_FLOAT, F(5)); N(N_END_SCALEFORM_MOVIE_METHOD); }
                else if (a[1] == "label" && a.size() > 2) { N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, g_stw, "SET_LABEL_TEXT"); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_TEXTURE_NAME_STRING, rest.substr(6).c_str()); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_BOOL, 0); N(N_END_SCALEFORM_MOVIE_METHOD); }
                else if (a[1] == "call" && a.size() > 2) { N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, g_stw, a[2].c_str()); for (size_t k = 3; k < a.size(); ++k) N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, (int)F((int)k)); N(N_END_SCALEFORM_MOVIE_METHOD); }
                Log("stw %s: movie %d loaded %d", a[1].c_str(), g_stw, NB(N<int>(N_HAS_SCALEFORM_MOVIE_LOADED, g_stw)) ? 1 : 0);
            }
        }
        else if (a[0] == "vehset" && a.size() > 1) {   // vehset proofs|tank|fires|explode|steer|vel: one of LocalOnline's puppet settings on the car you are in
            int v = InAnyVehicle() ? MyVehicle() : 0;
            if (v) {
                if (a[1] == "proofs") N(N_SET_ENTITY_PROOFS, v, 0, 0, 0, 1, 0, 0, 0, 0);
                else if (a[1] == "tank") N(N_SET_DISABLE_VEHICLE_PETROL_TANK_DAMAGE, v, 1);
                else if (a[1] == "fires") N(N_SET_DISABLE_VEHICLE_PETROL_TANK_FIRES, v, 1);
                else if (a[1] == "explode") N(N_SET_VEHICLE_EXPLODES_ON_HIGH_EXPLOSION_DAMAGE, v, 0);
                Log("vehset %s: engine %.0f", a[1].c_str(), N<float>(N_GET_VEHICLE_ENGINE_HEALTH, v));
            }
        }
        else if (a[0] == "camveh") {   // camveh: the test camera 6 m in front of the car you are in, a little to its left, on its bonnet
            int v = InAnyVehicle() ? MyVehicle() : 0;
            if (v) {
                Vec3 c = N<Vec3>(N_GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS, v, -2.5f, 6.5f, 1.4f), t = N<Vec3>(N_GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS, v, 0.f, 1.4f, 0.6f);
                if (!g_testCam) g_testCam = N<int>(N_CREATE_CAM, "DEFAULT_SCRIPTED_CAMERA", 1);
                N(N_SET_CAM_COORD, g_testCam, c.x, c.y, c.z); N(N_POINT_CAM_AT_COORD, g_testCam, t.x, t.y, t.z); N(N_SET_CAM_FOV, g_testCam, 45.f);
                N(N_SET_CAM_ACTIVE, g_testCam, 1); N(N_RENDER_SCRIPT_CAMS, 1, 0, 0, 1, 0, 0);
            }
        }
        else if (a[0] == "vehpuff" && a.size() > 3) {   // vehpuff <asset> <effect> <seconds> [bone]: a one-shot effect at a bone of your car every 250 ms (engine smoke tests)
            int v = InAnyVehicle() ? MyVehicle() : 0;
            if (v) {
                N(N_REQUEST_NAMED_PTFX_ASSET, a[1].c_str());
                for (int k = 0; k < 250 && !NB(N<int>(N_HAS_NAMED_PTFX_ASSET_LOADED, a[1].c_str())); ++k) Wait(20);
                int bone = N<int>(N_GET_ENTITY_BONE_INDEX_BY_NAME, v, a.size() > 4 ? a[4].c_str() : "engine");
                int n = (int)(F(3) * 4), ok = 0;
                for (int k = 0; k < n; ++k) {
                    Vec3 b = bone >= 0 ? N<Vec3>(N_GET_WORLD_POSITION_OF_ENTITY_BONE, v, bone) : N<Vec3>(N_GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS, v, 0.f, 1.6f, 0.5f);
                    N(N_USE_PARTICLE_FX_ASSET, a[1].c_str());
                    ok += NB(N<int>(N_START_PARTICLE_FX_NON_LOOPED_AT_COORD, a[2].c_str(), b.x, b.y, b.z, 0.f, 0.f, 0.f, 1.f, 0, 0, 0)) ? 1 : 0;
                    Wait(250);
                }
                Log("vehpuff %s/%s: loaded %d bone %d, %d of %d started", a[1].c_str(), a[2].c_str(), NB(N<int>(N_HAS_NAMED_PTFX_ASSET_LOADED, a[1].c_str())) ? 1 : 0, bone, ok, n);
            }
        }
        else if (a[0] == "vehfx" && a.size() > 2) {   // vehfx <asset> <effect> [bone]: a looped effect on a bone of the car you are in (default "engine"); vehfx off
            static int vfx = 0;
            if (vfx) { N(N_STOP_PARTICLE_FX_LOOPED, vfx, 0); vfx = 0; }
            int v = InAnyVehicle() ? MyVehicle() : 0;
            if (v && a[1] != "off") {
                N(N_REQUEST_NAMED_PTFX_ASSET, a[1].c_str());
                for (int k = 0; k < 250 && !NB(N<int>(N_HAS_NAMED_PTFX_ASSET_LOADED, a[1].c_str())); ++k) Wait(20);
                int bone = N<int>(N_GET_ENTITY_BONE_INDEX_BY_NAME, v, a.size() > 3 ? a[3].c_str() : "engine");
                N(N_USE_PARTICLE_FX_ASSET, a[1].c_str());
                vfx = N<int>(N_START_PARTICLE_FX_LOOPED_ON_ENTITY_BONE, a[2].c_str(), v, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, bone < 0 ? 0 : bone, 1.f, 0, 0, 0);
                Log("vehfx %s/%s: loaded %d bone %d handle %d", a[1].c_str(), a[2].c_str(), NB(N<int>(N_HAS_NAMED_PTFX_ASSET_LOADED, a[1].c_str())) ? 1 : 0, bone, vfx);
            }
        }
        else if (a[0] == "fx" && a.size() > 2) {   // fx <asset> <effect>: a looped particle effect 2 m ahead (finding effects); fx off
            static int fxh = 0;
            if (fxh) { N(N_STOP_PARTICLE_FX_LOOPED, fxh, 0); fxh = 0; }
            N(N_REQUEST_NAMED_PTFX_ASSET, a[1].c_str());
            for (int k = 0; k < 100 && !NB(N<int>(N_HAS_NAMED_PTFX_ASSET_LOADED, a[1].c_str())); ++k) Wait(20);
            Vec3 p = Ahead(Pos(Me()), N<float>(N_GET_ENTITY_HEADING, Me()), 2.f);
            N(N_USE_PARTICLE_FX_ASSET, a[1].c_str());
            fxh = N<int>(N_START_PARTICLE_FX_LOOPED_AT_COORD, a[2].c_str(), p.x, p.y, p.z + 1.f, 0.f, 0.f, 0.f, 1.f, 0, 0, 0, 1);
            Log("fx %s/%s: loaded %d handle %d", a[1].c_str(), a[2].c_str(), NB(N<int>(N_HAS_NAMED_PTFX_ASSET_LOADED, a[1].c_str())) ? 1 : 0, fxh);
        }
        else if (a[0] == "ray" && a.size() > 6) {   // ray x1 y1 z1 x2 y2 z2: the first thing in the way (placing doors)
            int r = N<int>(N_START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE, F(1), F(2), F(3), F(4), F(5), F(6), 1 | 16, Me(), 7);
            int hit = 0; Vec3 end{}, nrm{}; int ent = 0;
            if (r) N<int>(N_GET_SHAPE_TEST_RESULT, r, &hit, &end, &nrm, &ent);
            Log("ray: hit %d at %.2f %.2f %.2f normal %.2f %.2f %.2f ground %.2f", hit, end.x, end.y, end.z, nrm.x, nrm.y, nrm.z, GroundAt(end.x, end.y, end.z + 1.f, 0.f));
        }
        else if (a[0] == "hgrid" && a.size() > 6) {   // hgrid x0 y0 x1 y1 step ztop: the map's height and surface material on a grid (site surveys) -> hgrid.txt
            float x0 = F(1), y0 = F(2), x1 = F(3), y1 = F(4), st = std::max(0.5f, F(5)), zt = F(6);
            FILE *hf = std::fopen((g_dir + "hgrid.txt").c_str(), "w");
            int n = 0;
            for (float y = y0; y <= y1 && hf; y += st)
                for (float x = x0; x <= x1; x += st) {
                    int r = N<int>(N_START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE, x, y, zt, x, y, zt - 120.f, 1, 0, 7);
                    int hit = 0, ent = 0; uint32_t mat = 0; Vec3 end{}, nrm{};
                    if (r) N<int>(N_GET_SHAPE_TEST_RESULT_INCLUDING_MATERIAL, r, &hit, &end, &nrm, &mat, &ent);
                    std::fprintf(hf, "%.1f %.1f %.2f %08X %.2f\n", x, y, hit ? end.z : -999.f, mat, nrm.z);
                    if (++n % 400 == 0) Wait(0);
                }
            if (hf) std::fclose(hf);
            Log("hgrid: %d points", n);
        }
        else if (a[0] == "naptphoto" && a.size() > 1) {   // naptphoto <id>: a camera on the street looking at a new apartment's building (Dynasty 8 pictures)
            for (int k = 0; k < (int)g_naptProp.size(); ++k) if (a[1] == NEW_APTS[k].id) {
                const NewAptPlace *p = NaptPlaceOf(k);
                if (!g_naptResolved[k]) { Teleport(p->fx, p->fy - p->hy - 8.f, p->z, 0.f); Wait(3000); NaptResolve(k); }
                const OEntrance &e = g_naptBld[k].e[0];
                float dx = e.mx - p->fx, dy = e.my - p->fy, len = std::max(1.f, std::hypot(dx, dy));
                bool tower = !std::strncmp(p->kind, "loft", 4) || !std::strncmp(p->kind, "ocean", 5) || p->kind[0] == 'e' || p->kind[0] == 'h';
                // towers: from across the street, aimed half way up to the apartment's floor
                float back = tower ? 70.f : 16.f + std::max(p->hx, p->hy), up = tower ? 6.f : 4.f, aim = tower ? std::max(15.f, (p->z - e.mz) * 0.55f) : 2.5f;
                Vec3 c = V3(e.mx + dx / len * back, e.my + dy / len * back, e.mz + up);
                Vec3 at = V3(p->fx, p->fy, e.mz + aim);
                static int cam = 0;
                if (!cam || !NB(N<int>(N_DOES_CAM_EXIST, cam))) cam = N<int>(N_CREATE_CAM, "DEFAULT_SCRIPTED_CAMERA", 1);
                N(N_SET_CAM_COORD, cam, c.x, c.y, c.z);
                N(N_POINT_CAM_AT_COORD, cam, at.x, at.y, at.z);
                N(N_SET_CAM_FOV, cam, tower ? 55.f : 50.f);
                N(N_SET_CAM_ACTIVE, cam, 1);
                N(N_RENDER_SCRIPT_CAMS, 1, 0, 0, 1, 0, 0);
                N(N_SET_FOCUS_POS_AND_VEL, c.x, c.y, c.z, 0.f, 0.f, 0.f);
                Log("naptphoto %s: camera %.1f %.1f %.1f", a[1].c_str(), c.x, c.y, c.z);
                break;
            }
        }
        else if (a[0] == "napt" && a.size() > 1) {   // napt <id> [in]: go to a new apartment's door (in: inside, at GTA Online's entry spot)
            for (int k = 0; k < (int)g_naptProp.size(); ++k) if (a[1] == NEW_APTS[k].id) {
                if (a.size() > 2 && a[2] == "in") { EnterProperty(g_naptProp[k]); break; }
                const NewAptPlace *p = NaptPlaceOf(k);
                if (!g_naptResolved[k]) { Teleport(p->fx, p->fy - p->hy - 8.f, p->z, 0.f); Wait(3000); NaptResolve(k); }
                const OEntrance &e = g_naptBld[k].e[0];
                TeleportExact(e.mx, e.my, e.mz + 1.f, e.mh);
                break;
            }
        }
        else if (a[0] == "knoway") {   // knoway [go | wp x y]: the robotaxi fleet; go = stand next to the nearest one, wp = set a waypoint (testing)
            if (a.size() > 3 && a[1] == "wp") N(N_SET_NEW_WAYPOINT, (float)F(2), (float)F(3));
            Vec3 me = Pos(Me()); int best = -1; float bd = 1e9f;
            for (int i = 0; i < (int)g_kw.size(); ++i) {
                float d = Dist(Pos(g_kw[i].veh), me);
                Log("knoway %d: %.0f m, speed %.1f, hired %d", i, d, N<float>(N_GET_ENTITY_SPEED, g_kw[i].veh), g_kw[i].hired ? 1 : 0);
                if (d < bd) { bd = d; best = i; }
            }
            Log("knoway: %d cars, ride %d, available %d", (int)g_kw.size(), g_kwRide, KnowayAvailable() ? 1 : 0);
            if (a.size() > 1 && a[1] == "go" && best >= 0) {
                int v = g_kw[best].veh;
                N(N_TASK_VEHICLE_TEMP_ACTION, g_kw[best].driver, v, 6, 8000);
                Vec3 p = Pos(v); float h = N<float>(N_GET_ENTITY_HEADING, v) * 3.14159265f / 180.f;
                TeleportExact(p.x + std::cos(h) * 3.f, p.y + std::sin(h) * 3.f, p.z, 0.f);
            }
        }
        else if (a[0] == "traffic") Log("traffic: %d swaps, %d models streamed, %d seen", g_tSwapped, (int)g_tActive.size(), (int)g_tSeen.size());
        else if (a[0] == "blips") {   // blips [colour]: every icon on the map, with the script that made it
            for (int sp = 0; sp < 1000; ++sp) for (int b = N<int>(N_GET_FIRST_BLIP_INFO_ID, sp); NB(N<int>(N_DOES_BLIP_EXIST, b)); b = N<int>(N_GET_NEXT_BLIP_INFO_ID, sp)) {
                int c = N<int>(N_GET_BLIP_COLOUR, b), al = N<int>(N_GET_BLIP_ALPHA, b); Vec3 p = N<Vec3>(N_GET_BLIP_COORDS, b);
                if (al && (a.size() < 2 || c == std::atoi(a[1].c_str()))) Log("blip %d sprite %d colour %d alpha %d at %.0f %.0f", b, sp, c, al, p.x, p.y);
            }
        }
        else if (a[0] == "realweb") { RealWebOpen(a.size() > 1 ? a[1] : "WWW_EYEFIND_INFO"); }
        else if (a[0] == "webclose") RWClose();
        else if (a[0] == "webin") { if (g_rw.open) { RWInput(16); RWCall("GET_CURRENT_SELECTION"); g_rw.selRv = N<int>(N_END_SCALEFORM_MOVIE_METHOD_RETURN_VALUE); } }
        else if (a[0] == "webmouse") { if (g_rw.open) { RWCall("SET_MOUSE_INPUT"); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_FLOAT, (float)F(1)); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_FLOAT, (float)F(2)); RWEnd(); g_rw.lastMx = (float)F(1); g_rw.lastMy = (float)F(2); g_rw.mouseHoldUntil = Now() + 4000; } }
        else if (a[0] == "webbuy") {   // webbuy <model> [colour 0-7]: what ORDER on that vehicle's page does
            for (int i = 0; i < NWEB_VEHICLES; ++i)
                if (rest.rfind(WEB_VEHICLES[i].model, 0) == 0 && (rest.size() == std::strlen(WEB_VEHICLES[i].model) || rest[std::strlen(WEB_VEHICLES[i].model)] == ' ')) {
                    if (!g_rw.open) RealWebOpen(WEB_SITE_NAMES.at(WEB_VEHICLES[i].site));
                    RWBuyVehicle(WEB_VEHICLES[i], a.size() > 2 ? std::atoi(a[2].c_str()) : -1);
                    break;
                }
        }
        else if (a[0] == "phonescan") {   // phonescan [from to]: globals holding "CELL_" labels (find the phone's app table)
            int from = a.size() > 2 ? std::atoi(a[1].c_str()) : 8000, to = a.size() > 2 ? std::atoi(a[2].c_str()) : 12000, n = 0;
            for (int g = from; g < to && n < 80; ++g) {
                uint64_t *p = GlobalPtr(g);
                if (!p) break;
                char buf[17] = {}; std::memcpy(buf, p, 16);
                if (!std::strncmp(buf, "CELL_", 5)) { Log("phonescan: Global_%d = '%s'", g, buf); ++n; }
            }
            Log("phonescan: %d hits in %d..%d", n, from, to);
        }
        else if (a[0] == "globals") {   // globals <from> <count>: raw values (find arrays in this build)
            int from = (int)F(1), cnt = a.size() > 2 ? (int)F(2) : 40;
            std::string line;
            for (int g = from; g < from + cnt; ++g) {
                uint64_t *p = GlobalPtr(g);
                if (!p) break;
                line += std::to_string(g) + "=" + std::to_string((long long)*p) + " ";
                if ((g - from) % 10 == 9) { Log("globals: %s", line.c_str()); line.clear(); }
            }
            if (!line.empty()) Log("globals: %s", line.c_str());
        }
        else if (a[0] == "phonepic" && a.size() > 2) {   // phonepic <contact> <label>: that contact's picture label (Lester's silhouette test)
            if (uint64_t *e = GlobalPtr(PH_CHARS + std::atoi(a[1].c_str()) * PH_CHAR_STRIDE)) {
                char pic[16] = {}; std::strncpy(pic, a[2].c_str(), 15); std::memcpy(e + 7, pic, 16);
                std::string txd = Label(pic);
                if (!txd.empty()) N(N_REQUEST_STREAMED_TEXTURE_DICT, txd.c_str(), 0);
                Log("phonepic %s -> %s (%s, loaded %d)", a[1].c_str(), pic, txd.c_str(), txd.empty() ? 0 : (int)NB(N<int>(N_HAS_STREAMED_TEXTURE_DICT_LOADED, txd.c_str())));
            }
        }
        else if (a[0] == "phonechars") {   // the contact charsheet (Global_2350 in 3889): index, name, picture, known by
            uint64_t *owner = GlobalPtr(21650);
            Log("phonechars: phone owner Global_21650 = %lld", owner ? (long long)*owner : -1LL);
            for (int i = 0; i < 222; ++i) {
                uint64_t *e = GlobalPtr(2350 + i * 29);
                if (!e) break;
                char lab[17] = {}, txd[17] = {}; std::memcpy(lab, e + 3, 16); std::memcpy(txd, e + 7, 16);
                if (!lab[0]) continue;
                Log("phonechars: %3d %-10s %-28s %-16s known %lld %lld %lld %lld (n=%lld)", i, lab, Label(lab).c_str(), txd,
                    (long long)e[20], (long long)e[21], (long long)e[22], (long long)e[23], (long long)e[19]);
            }
        }
        else if (a[0] == "webcat") {   // webcat: per website, how many Online vehicles this build sells / lacks
            std::map<int, std::pair<int, int>> n;
            std::string lacking;
            for (int i = 0; i < NWEB_VEHICLES; ++i) {
                const WebVehicle &v = WEB_VEHICLES[i];
                bool ok = WebVehiclePrice(v) >= 0;
                (ok ? n[v.site].first : n[v.site].second)++;
                if (!ok && lacking.find(v.model) == std::string::npos) lacking += std::string(" ") + v.model;
            }
            for (auto &e : n) Log("webcat: site %d: %d sold, %d hidden", e.first, e.second.first, e.second.second);
            Log("webcat: hidden:%s", lacking.c_str());
            for (int i = 0; i < NWEB_VEHICLES; ++i) {   // vehicles known only by hash: their in-game names
                const WebVehicle &v = WEB_VEHICLES[i];
                if (std::strncmp(v.model, "0x", 2)) continue;
                const CatCar *c = FindCar(v.model);
                Log("webcat: site %d page %d %s = %s (%s, class %d, price %d)", v.site, v.page, v.model, c ? c->name.c_str() : "?",
                    N<const char *>(N_GET_DISPLAY_NAME_FROM_VEHICLE_MODEL, ModelHash(v.model)), c ? c->cls : -1, c ? c->price : -1);
            }
        }
        else if (a[0] == "delveh") {   // delveh <model>: undo a test purchase (the newest one of that model)
            for (int i = (int)g_garage.size() - 1; i >= 0; --i)
                if (g_garage[i].model == rest) { g_garage.erase(g_garage.begin() + i); g_personalIdx = -1; Save(); Log("delveh %s: removed", rest.c_str()); break; }
        }
        else if (a[0] == "webslot") {   // webslot <slot> <int> [str]: SET_DATA_SLOT + UPDATE_TEXT (tests)
            if (g_rw.open) {
                RWCall("SET_DATA_SLOT"); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, (int)F(1)); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, (int)F(2)); RWEnd();
                RWCall("UPDATE_TEXT"); RWEnd();
                Log("webslot %d %d", (int)F(1), (int)F(2));
            }
        }
        else if (a[0] == "webscroll") { if (g_rw.open) g_rw.scroll = (float)F(1); }
        else if (a[0] == "webgo") { if (g_rw.open) RWGo(a[1]); }
        else if (a[0] == "internet") { OpenInternet(); if (a.size() > 2) WebGo((int)F(1), (int)F(2), a.size() > 3 ? (int)F(3) : -1); }
        else if (a[0] == "where") { Vec3 p = Pos(Me()); Log("at %.2f %.2f %.2f heading %.1f ground %.2f interior %d", p.x, p.y, p.z, N<float>(N_GET_ENTITY_HEADING, Me()), GroundAt(p.x, p.y, p.z + 3.f, -999.f), N<int>(N_GET_INTERIOR_FROM_ENTITY, Me())); }
        else if (a[0] == "rmipl") { N(N_REMOVE_IPL, rest.c_str()); Wait(500); Log("ipl %s active=%d", rest.c_str(), N<int>(N_IS_IPL_ACTIVE, rest.c_str())); }
        else if (a[0] == "ipl") { N(N_REQUEST_IPL, rest.c_str()); Wait(500); Log("ipl %s active=%d", rest.c_str(), N<int>(N_IS_IPL_ACTIVE, rest.c_str())); }
        else if (a[0] == "iplq") Log("ipl %s active=%d", rest.c_str(), N<int>(N_IS_IPL_ACTIVE, rest.c_str()));
        else if (a[0] == "obj") {   // obj <archetype> [dx dy dz]: spawn one of our archetypes near the player
            uint32_t m = Joaat(a[1].c_str());
            Log("obj %s cdimage=%d valid=%d", a[1].c_str(), N<int>(N_IS_MODEL_IN_CDIMAGE, m), N<int>(N_IS_MODEL_VALID, m));
            if (LoadModel(m)) { Vec3 p = Pos(Me()); int o = N<int>(N_CREATE_OBJECT_NO_OFFSET, m, p.x + F(2), p.y + F(3), p.z + F(4), 0, 0, 0, 0); N(N_FREEZE_ENTITY_POSITION, o, 1); Log("obj created %d", o); }
            else Log("obj model did not load");
        }
        else if (a[0] == "cam") {   // cam x y z pitch heading [fov]: scripted camera for screenshots
            static int cam = 0;
            if (!cam || !NB(N<int>(N_DOES_CAM_EXIST, cam))) cam = N<int>(N_CREATE_CAM, "DEFAULT_SCRIPTED_CAMERA", 1);   // a death destroys script cameras
            N(N_SET_CAM_COORD, cam, F(1), F(2), F(3));
            N(N_SET_CAM_ROT, cam, F(4), 0.f, F(5), 2);
            N(N_SET_CAM_FOV, cam, a.size() > 6 ? F(6) : 60.f);
            N(N_SET_CAM_ACTIVE, cam, 1);
            N(N_RENDER_SCRIPT_CAMS, 1, 0, 0, 1, 0, 0);
            N(N_SET_FOCUS_POS_AND_VEL, F(1), F(2), F(3), 0.f, 0.f, 0.f);
        }
        else if (a[0] == "camoff") { N(N_RENDER_SCRIPT_CAMS, 0, 0, 0, 1, 0, 0); N(N_CLEAR_FOCUS); }
        else if (a[0] == "mhchide") MhcInit();
        else if (a[0] == "freeze") N(N_FREEZE_ENTITY_POSITION, Me(), (int)F(1));
        else if (a[0] == "god") { N(N_SET_ENTITY_INVINCIBLE, Me(), 1); }
        else if (a[0] == "wanted0") N(N_CLEAR_PLAYER_WANTED_LEVEL, Player());
    }
}

// ---------------------------------------------------------------- Main loop
static int g_backSince = -1;
static void OnKey(DWORD key, WORD, BYTE scan, BOOL ext, BOOL alt, BOOL wasDownBefore, BOOL isUpNow) {
    if (ComputerKey(key, scan, ext, alt, isUpNow)) return;      // typing on a computer (Computer.inc)
    if (isUpNow || wasDownBefore) return;
    if (key == 'M') g_wantMenu = true;
}

static void ApplyOnlineMap(bool force) {
    if (!g_optMpMap && !force) return;
    Log("ON_ENTER_MP...");
    N(N_ON_ENTER_MP);
    Log("instance priority...");
    N(N_SET_INSTANCE_PRIORITY_MODE, 1);
    for (auto &ipl : Split(WORLD_IPLS, ';')) if (!ipl.empty()) { Log("ipl %s", ipl.c_str()); N(N_REQUEST_IPL, ipl.c_str()); }
    Log("online map loaded");
}

// Starting state of a new profile (story: what the first versions gave; YOU: a new Online player).
static void EnsureDefaults() {
    if (!g_starter) { g_starter = true; AddCash(50000); Save(); Notify("~g~Gori Online~s~: here's your ~g~$50,000~s~ starter bonus."); }
    if (MapPack() && !Owns("Isla Neon Villa")) { g_props.push_back("Isla Neon Villa"); Save(); }
}
// GTA Local Online switched between the story characters and YOU: put the other profile in place.
static void SwitchProfile(bool you) {
    Log("profile switch -> %s", you ? "YOU (Local Online)" : "story");
    if (!g_profileYou) { SyncPersonal(); Save(); }   // story -> YOU: the .ini gets the latest state
    if (g_mActive) { CoopReport(COOP_CLOSED, (int)g_mStep, Pos(Me()), ""); CleanupMission(); }
    ClearGarageCars(0);
    g_garProp = -1;
    if (Exists(g_personal)) { N(N_SET_ENTITY_AS_NO_LONGER_NEEDED, &g_personal); }   // left where it is, no longer ours
    RemoveBlip(g_personalBlip);
    g_personal = 0; g_personalIdx = -1;
    g_inside = -1;
    g_webOpen = false;
    if (g_menuOpen) CloseMenu();
    bool mpMap = g_optMpMap, island = g_optIsland;
    ResetState();
    g_profileYou = you;
    Load();
    g_optMpMap = mpMap; g_optIsland = island;
    if (!you) TrackCharacter();
    AssignGarages();
    EnsureDefaults();
    g_lastLevel = LevelOf(g_rp);
    Save();
    RefreshPropertyBlips();
    Notify(you ? "~g~Gori Online~s~: Local Online profile loaded (rank " + std::to_string(g_lastLevel) + ", " + std::to_string((int)g_props.size()) + " properties)."
               : "~g~Gori Online~s~: Story Mode profile loaded.");
}
static void ProfileTick() {
    bool you = YouActive();
    if (you != g_profileYou) SwitchProfile(you);
}

// the GodEye camera client (LocalOnline's [camera] enabled = true, 2026-11-16): a GTA with no player, only a camera. Gori
// gives it the world the players see (our island's map, Online's map, the finished Mile High Club, the towers' night
// models) and nothing else: no menus, no notifications, no character, no saving
static bool CameraClient() {
    std::ifstream f(g_dir + "LocalOnline/client.toml");   // (next to GTA5.exe: the working directory is not always there)
    std::string line; bool inCam = false;
    while (std::getline(f, line)) {
        size_t a = line.find_first_not_of(" 	");
        if (a == std::string::npos || line[a] == '#') continue;
        if (line[a] == '[') { inCam = line.compare(a, 8, "[camera]") == 0; continue; }
        if (inCam && line.find("enabled") != std::string::npos && line.find("true") != std::string::npos) return true;
    }
    return false;
}
static void CameraWorldMain() {
    while (!NB(N<int>(N_IS_PLAYER_PLAYING, Player()))) Wait(500);
    Log("Gori Online: camera client, the world only");
    MhcInit();
    N(N_REQUEST_IPL, "islaneon");
    int mpMapAt = Now() + 25000;
    for (;;) {
        if (mpMapAt && Now() > mpMapAt && !NB(N<int>(N_GET_IS_LOADING_SCREEN_ACTIVE))) { mpMapAt = 0; ApplyOnlineMap(true); Log("camera: Online's map applied"); }
        NightModelsTick();
        Wait(0);
    }
}
static void ScriptMain() {
    if (CameraClient()) { CameraWorldMain(); return; }
    BuildProps();
    FcExtendProps();
    Load();
    g_lastLevel = LevelOf(g_rp);
    g_rand = (unsigned)GetTickCount();
    while (!NB(N<int>(N_IS_PLAYER_PLAYING, Player()))) Wait(500);
    Log("Gori Online v3 started (map pack %s, %d properties, %d vehicles owned)", MapPack() ? "yes" : "no", NPROPS, (int)g_garage.size());
    TrackCharacter();
    Log("character %d", g_char);
    EnsureDefaults();
    // the Online map (ON_ENTER_MP) froze the game when called right at story-mode load, so it waits until the world has settled
    int mpMapAt = Now() + 25000;
    BuildCatalog();
    WebApplyOnlinePrices();
    TrafficInit();
    MhcInit();
    N(N_REQUEST_IPL, "islaneon");
    Log("island map DLC: %s (islaneon_villa %s, islaneon_ter_3_3_land %s)", NB(N<int>(N_IS_MODEL_IN_CDIMAGE, Joaat("islaneon_villa"))) ? "LOADED" : "NOT LOADED",
        NB(N<int>(N_IS_MODEL_VALID, Joaat("islaneon_villa"))) ? "valid" : "invalid", NB(N<int>(N_IS_MODEL_IN_CDIMAGE, Joaat("islaneon_ter_3_3_land"))) ? "ok" : "missing");
    AssignGarages();
    Save();
    RefreshPropertyBlips();
    N(N_SET_CREATE_RANDOM_COPS, 1);
    g_nextEvent = Now() + 120000;
    ContactsInit();
    Notify("~g~Gori Online~s~ loaded. Press ~b~M~s~ (or hold ~b~Back~s~ on a controller) for the interaction menu.");
    for (;;) {
        if (mpMapAt && Now() > mpMapAt && !NB(N<int>(N_GET_IS_LOADING_SCREEN_ACTIVE))) { mpMapAt = 0; ApplyOnlineMap(false); }
        ProfileTick();
        OnlineMapTick(mpMapAt == 0);
        if (!g_profileYou) TrackCharacter();
        JobSessionTick();
        LivingWorld();
        if (YouActive()) N(N_DISABLE_CONTROL_ACTION, 0, 244, 1);   // INPUT_INTERACTION_MENU: story mode's own menu (Quick GPS / Director Mode) stays shut
        EngineOnlineTick(); StoryScriptsTick();
        VehBlipsTick();
        PlayerInfoTick();
        PassiveTick();
        if (Freemode()) DoorsTick();
        // Esc on one of our screens: if the pause menu opens all the same, it goes away at once
        if (Now() < g_noPauseUntil) {
            for (int g : {0, 2}) for (int k : {199, 200}) N(N_DISABLE_CONTROL_ACTION, g, k, 1);
            if (NB(N<int>(N_IS_PAUSE_MENU_ACTIVE))) { N(N_SET_FRONTEND_ACTIVE, 0); Log("pause menu closed after Esc"); }
        }
        CoronaTick(); JobPhotoTick(); SpinnerTick(); if (g_slowMs > 0) Sleep(g_slowMs);
        NextJobTick();
        WorldJobsTick();
        PauseOnlineTick();
        if (Freemode()) ContactInviteTick();
        if (CoronaActive() || NjActive()) { g_wantMenu = false; g_backSince = 0x3fffffff; if (g_menuOpen) CloseMenu(); }   // the lobby has the screen
        // Controller: hold Back/Select like Online's interaction menu
        bool pad = !NB(N<int>(N_IS_USING_KEYBOARD_AND_MOUSE, 2));
        if (pad && !CoronaActive() && !CtlPaused() && !g_rw.open && !g_webOpen && NB(N<int>(N_IS_CONTROL_PRESSED, 0, 0))) {
            if (g_backSince < 0) g_backSince = Now();
            else if (Now() - g_backSince > 500 && !g_menuOpen) { g_menuOpen = true; g_stack.clear(); Open(M_MAIN); g_backSince = 0x3fffffff; }
        } else g_backSince = -1;
        if (g_wantMenu) {
            g_wantMenu = false;
            if (g_menuOpen) CloseMenu(); else { g_menuOpen = true; g_stack.clear(); Open(M_MAIN); }
        }
        PadLogTick();
        MenuTick();
        RankTick();
        if (!g_menuOpen) DrawRank(false);
        DrawShard(); DrawStw();
        JobCelebrationTick();
        if (g_hgTest == 1 && g_drill.on && DrillTick() > 0) { DrillEnd(); g_hgTest = 0; Log("hgame: drill done"); }
        if (g_hgTest == 2 && g_hack.on) { int hr = HackTick(); if (hr) { HackEnd(); g_hgTest = 0; Log("hgame: hack %s", hr > 0 ? "done" : "left"); } }
        MissionTick();
        CoopTick();
        RaceTick();
        AcidTick();
        DmTick();
        SvTick();
        ArenaWarTick();
        // freemode only (a job is played in its own session, JobSession.inc); production and the phone go on
        bool fm = Freemode();
        if (fm) ArenaWarWorldTick();
        if (fm || g_inside >= 0) PropertiesTick();   // inside a property (a heist from the planning board) it still runs
        BuzzTick(); IpTick(); OrgTick(); OrgPhoneTick();
        if (fm && MapPack()) { DcDoorTick(); PlazaTick(); GardensTick(); GardensValetTick(); }
        NaptHideTick();
        NightModelsTick();
        BusinessTick();
        if (fm) { IslandLifeTick(); GarageTick(); }
        HarbourTick();
        PersonalSyncTick();
        CommandTick();
        CayoTick();
        if (fm) CasinoTick();
        PhoneTick();
        { static int tags = 1; int on = !(g_rw.open || g_webOpen || g_app.kind); if (on != tags && LO().setNameTags) { tags = on; LO().setNameTags(on); } }
        if (fm) { SpecialVehiclesTick(); ShopsTick(); BoutiqueTick(); ModShopTick(); }
        InternetTick();
        SfDebugTick(); FeDebugTick();
        BizAppTick();
        TrafficTick();
        if (fm) { KnowayTick(); Events(); }
        FiresTick(); if (fm || GaBusy()) ActivitiesTick();   // last: its prompts give way to everybody else's
        ComputerTick();
        Progress();
        ControlsTick();
        Wait(0);
    }
}

#include "CrashTrace.inc"
BOOL APIENTRY DllMain(HMODULE mod, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        char path[MAX_PATH]; GetModuleFileNameA(mod, path, MAX_PATH);
        std::string p(path); size_t s = p.find_last_of("\\/");
        g_dir = s == std::string::npos ? std::string() : p.substr(0, s + 1);
        g_iniPath = g_dir + "GoriOnline.ini";
        if (!BindScriptHook()) return TRUE;
        TraceInit();
        shv_scriptRegister(mod, ScriptMain);
        shv_keyboardRegister(OnKey);
    } else if (reason == DLL_PROCESS_DETACH) {
        if (shv_scriptUnregister) shv_scriptUnregister(mod);
        if (shv_keyboardUnregister) shv_keyboardUnregister(OnKey);
    }
    return TRUE;
}
