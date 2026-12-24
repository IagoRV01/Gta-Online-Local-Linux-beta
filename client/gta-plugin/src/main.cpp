// GTA Local Online — client plugin (ScriptHookV .asi) for GTA V Legacy, runs under Proton on the BC-250.
// Phase 1: the custom freemode "YOU" character with local persistence.
// Files: <GTA folder>\LocalOnline\ (client.toml, LocalOnline.log, LocalOnline.cmd, cache\, backups\).
#include <ctime>
#include <windows.h>
#include <cstring>
#include <string>
#include "common/log.h"
#include "common/toml.h"
#include "engine/crash.h"
#include "engine/gta.h"
#include "engine/shv.h"
#include "game/combat.h"
#include "game/jobs.h"
#include "game/hud.h"
#include "game/remote.h"
#include "game/creations.h"
#include "game/devcmd.h"
#include "game/economy.h"
#include "game/net_client.h"
#include "game/session.h"
#include "game/world_sync.h"
#include "ui/startup.h"
#include "game/camera_client.h"
#include "game/link.h"
#include "game/population.h"

#define LOCALONLINE_VERSION "0.4.0"

static std::string g_dir;
static session::Config g_cfg;

static int ParseKey(const std::string &s, int def) {
    if (s.size() >= 2 && (s[0] == 'F' || s[0] == 'f')) {
        int n = std::atoi(s.c_str() + 1);
        if (n >= 1 && n <= 24) return VK_F1 + n - 1;
    }
    if (s.size() == 1 && isalnum((unsigned char)s[0])) return toupper((unsigned char)s[0]);
    return def;
}

// play.txt, written by the launcher right before it starts the game: used once, and only while it is fresh
static bool TakePlay() {
    FILE *f = std::fopen((g_dir + "play.txt").c_str(), "rb");
    if (!f) return false;
    char b[256];
    size_t n = std::fread(b, 1, sizeof b - 1, f);
    std::fclose(f);
    b[n] = 0;
    std::remove((g_dir + "play.txt").c_str());
    const char *at = std::strstr(b, "at=");
    long long age = at ? (long long)std::time(nullptr) - std::atoll(at + 3) : 1000000;
    bool go = std::strstr(b, "enter=1") && age > -120 && age < 15 * 60;
    LOGI("client", "-", "play.txt from the launcher: %s (%lld s ago)", go ? "straight in" : "too old", age);
    return go;
}
static void ScriptMain() {
    logx::Open(g_dir + "LocalOnline.log");
    toml::Doc cfg;
    std::string err;
    bool haveCfg = toml::LoadFile(g_dir + "client.toml", cfg, err);
    logx::SetMinLevel(cfg.Bool("debug.debug", false) ? logx::Level::Debug : logx::Level::Info);
    LOGI("client", "-", "GTA Local Online %s starting (dir %s)", LOCALONLINE_VERSION, g_dir.c_str());
    if (!haveCfg) LOGW("config", "-", "client.toml not loaded (%s); using defaults", err.c_str());

    g_cfg.menuKey = ParseKey(cfg.Str("client.menu_key", "F10"), VK_F10);
    g_cfg.autosaveSeconds = (int)cfg.Int("client.autosave_seconds", 15);
    if (g_cfg.autosaveSeconds < 5) g_cfg.autosaveSeconds = 5;
    g_cfg.cacheDir = g_dir + "cache\\";
    g_cfg.server.enabled = cfg.Bool("server.enabled", true);
    g_cfg.server.host = cfg.Str("server.address", "127.0.0.1");
    g_cfg.server.port = (int)cfg.Int("server.port", 4499);
    g_cfg.server.playerName = cfg.Str("player.name", "Player");
    const sync::Settings home = g_cfg.server;   // the server of client.toml
    link::Init(g_dir);
    if (std::string inv = cfg.Str("server.invite", ""), e; !inv.empty() && !link::HasInvite() && !link::TakeInvite(inv, e)) LOGW("config", "-", "server.invite: %s", e.c_str());
    // the launcher's part: the character's own folder for the server it chose, and "go straight in"
    std::string cache = cfg.Str("server.cache", "");
    for (char ch : cache) if (!isalnum((unsigned char)ch) && ch != '-' && ch != '_') { cache.clear(); break; }
    if (cache.size() > 80) cache.clear();
    const std::string chosen = link::Use() ? link::ServerId() : "";
    const bool straight = TakePlay();
    // Every server has its own character: a friend's keeps its token and cache apart from the home one's
    auto pick = [&] {
        g_cfg.server = home;
        g_cfg.server.invite = link::Use();
        const bool same = !cache.empty() && (link::Use() ? link::ServerId() : "") == chosen;
        g_cfg.cacheDir = g_dir + (same ? cache : link::Use() ? "cache-" + link::ServerId() : std::string("cache")) + "\\";
    };
    pick();
    g_cfg.backupDir = g_dir + "backups\\";
    devcmd::Init(g_dir + "LocalOnline.cmd", cfg.Bool("debug.remote_commands", false));
    gta::SetWaitHook([] {
        // Long game freezes (seen on the BC-250 while it swaps) explain network timeouts: log them.
        static unsigned long long last = 0;
        unsigned long long now = GetTickCount64();
        if (last && now - last > 2500) LOGW("client", "-", "game froze for %llu ms", now - last);
        last = now;
        net::Service();
    });

    while (!gta::PlayerPlaying()) gta::Wait(500);
    if (cfg.Bool("camera.enabled", false)) {   // Phase 12: this game is a GodEye camera, not a player
        camera_client::Settings cs;
        cs.host = g_cfg.server.host;
        cs.port = g_cfg.server.port;
        cs.name = cfg.Str("camera.name", "Camera 1");
        cs.tokenFile = g_dir + "camera.token";
        camera_client::Run(cs);
    }
    session::Init(g_cfg);
    LOGI("client", "-", "player ready");
    if (cfg.Bool("client.startup_menu", true)) {
        startup::Info info;
        info.characterName = session::CharacterName();
        info.character = session::SavedCharacter();
        auto fill = [&](startup::Info &i) {
            i.characterName = session::CharacterName();
            i.character = session::SavedCharacter();
            i.server = link::Use() ? "Invite" : "Home network";
            if (link::Use()) link::Start(home.playerName);   // it opens its way while the player looks at the menu
        };
        auto change = [&, fill](startup::Info &i) { pick(); session::UseServer(g_cfg.server, g_cfg.cacheDir); fill(i); };
        fill(info);
        info.straight = straight;
        info.ready = [] { return !link::Use() || link::Get().phase != 1; };
        info.portrait = [] { return g_cfg.cacheDir + "portrait.bmp"; };
        info.serverText = [&home] { return link::Use() ? link::Line() : "Server " + home.host + ":" + std::to_string(home.port); };
        info.switchServer = [change](startup::Info &i) -> std::string {
            if (!link::HasInvite()) return "You have no invite yet: copy a friend's code and select Paste Invite Code.";
            link::SetUse(!link::Use());
            change(i);
            return link::Use() ? "The friend's server. Your character there is another one." : "The server of your home network.";
        };
        info.pasteInvite = [change](startup::Info &i) -> std::string {
            std::string e;
            if (!link::PasteInvite(e)) return e;
            change(i);
            return "Invite saved. Select Play GTA Online to join.";
        };
        if (startup::Run(info) == startup::Choice::LocalOnline) session::EnterYou();
    }
    if (!session::InYou()) gta::Notify("~b~GTA Local Online " LOCALONLINE_VERSION "~s~  ~y~" + cfg.Str("client.menu_key", "F10") + "~s~ menu.");

    for (;;) {
        session::Tick();
        gta::Wait(0);
    }
}

// ---- exports for other ScriptHookV mods (e.g. Gori Online) --------------------------------------
// Resolve with GetProcAddress(GetModuleHandleA("LocalOnline.asi"), "..."). Call only from a script
// fiber (ScriptHookV runs all scripts on the game thread, so no locking is needed).
// v2: wallet + Maze Bank. GetMoney/AddMoney keep their v1 meaning (total, earnings to the bank).
// v3: GetData/SetData, per-character data for other mods (Gori Online's properties, businesses...).
// v4: the Maze Bank transaction log. RequestLedger asks the server; GetLedger copies the last answer
//     as lines "delta<TAB>account<TAB>reason" (account 0 wallet, 1 bank), newest first, and returns
//     its length (call with cap 0 for the size); LedgerRevision changes when a new answer arrives.
static int CopyOut(const std::string &text, char *buf, int cap) {
    if (buf && cap > 0) {
        size_t n = text.size() < (size_t)cap - 1 ? text.size() : (size_t)cap - 1;
        memcpy(buf, text.data(), n);
        buf[n] = 0;
    }
    return (int)text.size();
}
// API v5: co-op jobs (see game/jobs.h)
extern "C" __declspec(dllexport) bool LocalOnline_JobOpen(const char *title, float x, float y, float z, int payout) {
    return jobs::Open(title ? title : "Job", proto::Vec3{x, y, z}, payout > 0 ? (uint32_t)payout : 0);
}
extern "C" __declspec(dllexport) void LocalOnline_JobUpdate(int status, int step, float x, float y, float z, const char *text) {
    jobs::Update((uint8_t)status, (uint16_t)step, proto::Vec3{x, y, z}, text ? text : "");
}
extern "C" __declspec(dllexport) void LocalOnline_JobJoin(unsigned id) { jobs::Join(id); }
// API v9: player messages (protocol v14): to another player's mod (to 0 = everyone in our session), and the ones received
extern "C" __declspec(dllexport) bool LocalOnline_SendPlayerMessage(unsigned to, const char *kind, const char *text) {
    return jobs::SendPlayerMessage((uint16_t)to, kind ? kind : "", text ? text : "");
}
extern "C" __declspec(dllexport) int LocalOnline_TakePlayerMessages(char *buf, int cap) { return CopyOut(jobs::TakePlayerMessages(), buf, cap); }
extern "C" __declspec(dllexport) int LocalOnline_JobRevision() { return jobs::Revision(); }
extern "C" __declspec(dllexport) int LocalOnline_GetJobs(char *buf, int cap) { return CopyOut(jobs::ListText(), buf, cap); }
extern "C" __declspec(dllexport) int LocalOnline_GetJobState(char *buf, int cap) { return CopyOut(jobs::StateText(), buf, cap); }
// API v6: races (kind 1 jobs: synchronized start, progress, standings)
extern "C" __declspec(dllexport) bool LocalOnline_JobOpenKind(const char *title, float x, float y, float z, int payout, int kind) {
    uint8_t k = kind == 1 ? proto::kJobRace : kind == 2 ? proto::kJobDeathmatch : kind == 3 ? proto::kJobSurvival : kind == 4 ? proto::kJobScored : proto::kJobMission;   // 2: deathmatch (scores from deaths), 3: survival (kills + waves via RaceProgress), 4: a scored event (API v13: the score via RaceProgress)
    return jobs::Open(title ? title : "Job", proto::Vec3{x, y, z}, payout > 0 ? (uint32_t)payout : 0, k);
}
extern "C" __declspec(dllexport) void LocalOnline_RaceProgress(int checkpoints, int finishMs) {
    // API v15: finishMs -1 in a scored event or a deathmatch = you only watch it (not ranked, not paid)
    jobs::RaceProgress((uint16_t)(checkpoints < 0 ? 0 : checkpoints), finishMs == -1 ? proto::kJobWatching : finishMs > 0 ? (uint32_t)finishMs : 0);
}
extern "C" __declspec(dllexport) int LocalOnline_GetRaceStandings(char *buf, int cap) { return CopyOut(jobs::StandingsText(), buf, cap); }
extern "C" __declspec(dllexport) int LocalOnline_ApiVersion() { return 20; }
// API v17: Gori's spawn location: a freemode death respawns YOU there, not at a hospital (x = y = 0: none). inside = 1:
// the caller takes the player into that home right after (the screen stays black until it fades in, 12 s at most).
extern "C" __declspec(dllexport) int LocalOnline_LastRespawnKind() { return session::LastRespawnKind(); }   // v17: 0 hospital, 1 job, 2 spawn location
extern "C" __declspec(dllexport) void LocalOnline_SetHomeRespawn(float x, float y, float z, float h, int inside) { session::SetHomeRespawn(x, y, z, h, inside != 0); }
// API v16: the shared NPCs (protocol v16). PopMode: 0 our own world, 1 our game owns the job's NPCs for its crew (the host),
// 2 the host's game owns them and we draw them (a member: spawn no enemies of your own). PopHostiles: the host's hostile
// mission NPCs alive here. PopKills: how many of the host's mission NPCs our player killed (a counter). PopShown: one of
// our NPCs/vehicles that the other players already draw (swap or delete it and they see it vanish).
extern "C" __declspec(dllexport) int LocalOnline_PopMode() { return population::GoriMode(); }
extern "C" __declspec(dllexport) int LocalOnline_PopHostiles() { return population::Hostiles(); }
extern "C" __declspec(dllexport) int LocalOnline_PopKills() { return population::MissionKills(); }
extern "C" __declspec(dllexport) bool LocalOnline_PopShown(int entity) { return population::Shown(entity); }
// API v14: vehicle damage sync: the player (netId, 0 nobody) whose weapons last damaged the vehicle we drive, within that many ms
extern "C" __declspec(dllexport) unsigned LocalOnline_LastVehicleAttacker(int withinMs) { return combat::LastVehicleAttacker(withinMs); }
// API v11: a job's respawn point instead of the nearest hospital (validMs from now), and how many times YOU has respawned
extern "C" __declspec(dllexport) void LocalOnline_SetRespawnPoint(float x, float y, float z, float h, int validMs) { session::SetRespawnPoint(x, y, z, h, validMs); }
extern "C" __declspec(dllexport) int LocalOnline_RespawnCount() { return session::RespawnCount(); }
// API v12: another player's puppet ped (0 if none here), and holding the puppets still while a cutscene animates them
extern "C" __declspec(dllexport) int LocalOnline_GetPlayerPed(unsigned netId) { return remote::PedOf((uint16_t)netId); }
extern "C" __declspec(dllexport) void LocalOnline_HoldPuppets(int ms) { remote::HoldPuppets(ms); }
// API v10: hold the server's clock and weather off while a job sets its own (a race's time of day and weather)
extern "C" __declspec(dllexport) void LocalOnline_SetWorldHold(int hold) { world_sync::SetHold(hold != 0); }
// API v7: Gori's rank and flags (passive mode, in a solo activity) for the player lists and the sessions,
// and every known player for Gori's menus ("netId|name|rank|flags|session|sameSession" lines).
extern "C" __declspec(dllexport) void LocalOnline_SetPlayerInfo(int rank, int flags) { remote::SetMyInfo(rank, flags); }
extern "C" __declspec(dllexport) int LocalOnline_GetPlayers(char *buf, int cap) { return CopyOut(remote::PlayersText(), buf, cap); }
extern "C" __declspec(dllexport) unsigned LocalOnline_GetSession() { return remote::MySession(); }
extern "C" __declspec(dllexport) int LocalOnline_GetPlayerName(char *buf, int cap) { return CopyOut(session::DisplayName(), buf, cap); }
extern "C" __declspec(dllexport) void LocalOnline_HighlightPlayer(unsigned netId, int ms) { remote::Highlight((uint16_t)netId, ms); }
// API v20: organisations: the HUD colour of a player's (0 none; +0x1000 off the map), 0 = yourself
extern "C" __declspec(dllexport) void LocalOnline_SetNameTags(int on) { remote::SetNameTags(on != 0); }
extern "C" __declspec(dllexport) void LocalOnline_SetPlayerOrg(unsigned netId, int hud, int tag, const char *name) { remote::SetOrg((uint16_t)netId, hud, tag, name); }
// API v20: the Creator's jobs (creations.h): publish one of yours, delete it, the list, the last answer ("ok|id|reason")
extern "C" __declspec(dllexport) bool LocalOnline_PublishCreation(const char *id, const char *kind, const char *title, const char *data) { return id && kind && title && data && creations::Publish(id, kind, title, data); }
extern "C" __declspec(dllexport) bool LocalOnline_DeleteCreation(const char *id) { return id && creations::Delete(id); }
extern "C" __declspec(dllexport) int LocalOnline_GetCreations(char *buf, int cap) { return CopyOut(creations::ListText(), buf, cap); }
extern "C" __declspec(dllexport) int LocalOnline_CreationResult(char *buf, int cap) { return CopyOut(creations::TakeResult(), buf, cap); }
extern "C" __declspec(dllexport) void LocalOnline_ShareEntity(int entity, bool on) { population::Share(entity, on); }   // API v21: Isla Neón's traffic and people
// API v18: "Leave GTA Online" from the pause menu: saves and goes back to the story character
extern "C" __declspec(dllexport) void LocalOnline_ExitToStory() { devcmd::PushFront("exit"); }
extern "C" __declspec(dllexport) bool LocalOnline_IsYouActive() { return session::InYou(); }
extern "C" __declspec(dllexport) long long LocalOnline_GetMoney() { return session::Money(); }
extern "C" __declspec(dllexport) bool LocalOnline_AddMoney(long long delta, const char *reason) { return session::AddMoney(delta, reason); }
extern "C" __declspec(dllexport) long long LocalOnline_GetWallet() { return session::Wallet(); }
extern "C" __declspec(dllexport) long long LocalOnline_GetBank() { return session::Bank(); }
extern "C" __declspec(dllexport) bool LocalOnline_Spend(long long amount, const char *reason, bool preferBank) { return session::Spend(amount, reason, preferBank); }
extern "C" __declspec(dllexport) int LocalOnline_GetData(const char *key, char *buf, int cap) { return session::GetData(key, buf, cap); }
extern "C" __declspec(dllexport) bool LocalOnline_SetData(const char *key, const char *value) { return session::SetData(key, value); }
extern "C" __declspec(dllexport) bool LocalOnline_ChangeAccount(int account, long long delta, const char *reason) { return session::ChangeAccount(account, delta, reason); }
// API v8: the outfit worn now becomes the character's (Gori's apartment wardrobe)
extern "C" __declspec(dllexport) bool LocalOnline_AdoptOutfit() { return session::AdoptOutfit(); }
extern "C" __declspec(dllexport) int LocalOnline_InfoState() { return hud::InfoState(); }   // Gori shows the rank bar with the player list
// API v19: barbers, tattoo parlours and clothes stores (session.h: GetLook / SetLook)
extern "C" __declspec(dllexport) int LocalOnline_GetLook(char *buf, int cap) {
    std::string t = session::GetLook();
    if (buf && cap > 0) { std::strncpy(buf, t.c_str(), cap - 1); buf[cap - 1] = 0; }
    return (int)t.size();
}
extern "C" __declspec(dllexport) bool LocalOnline_SetLook(const char *text, bool save) { return session::SetLook(text, save); }
extern "C" __declspec(dllexport) void LocalOnline_RequestLedger() { if (session::InYou()) economy::RequestLedger(); }
extern "C" __declspec(dllexport) int LocalOnline_LedgerRevision() { return economy::LedgerRevision(); }
extern "C" __declspec(dllexport) int LocalOnline_GetLedger(char *buf, int cap) {
    std::string text;
    for (const auto &row : economy::Ledger()) text += std::to_string(row.delta) + "\t" + std::to_string(row.account) + "\t" + row.reason + "\n";
    if (buf && cap > 0) {
        size_t n = text.size() < (size_t)cap - 1 ? text.size() : (size_t)cap - 1;
        memcpy(buf, text.data(), n);
        buf[n] = 0;
    }
    return (int)text.size();
}

static void OnKey(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL wasDownBefore, BOOL isUpNow) {
    if (isUpNow || wasDownBefore) return;
    if (camera_client::Active()) return;   // a camera has no menus
    session::OnKey(key);
}

BOOL APIENTRY DllMain(HMODULE mod, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        char path[MAX_PATH];
        GetModuleFileNameA(mod, path, MAX_PATH);
        std::string p(path);
        size_t s = p.find_last_of("\\/");
        g_dir = (s == std::string::npos ? std::string() : p.substr(0, s + 1)) + "LocalOnline\\";
        CreateDirectoryA(g_dir.c_str(), nullptr);
        if (!shv::Bind()) return TRUE;
        crashlog::InstallCrashLogger(mod);
        shv::scriptRegister(mod, ScriptMain);
        shv::keyboardRegister(OnKey);
    } else if (reason == DLL_PROCESS_DETACH) {
        if (shv::scriptUnregister) shv::scriptUnregister(mod);
        if (shv::keyboardUnregister) shv::keyboardUnregister(OnKey);
    }
    return TRUE;
}
