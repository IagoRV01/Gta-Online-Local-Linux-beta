#include "game/link.h"
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include "common/log.h"

namespace link {

namespace {
std::string g_dir, g_code, g_loadError;
bool g_use = false;
int g_port = 0;
HMODULE g_dll = nullptr;
bool g_tried = false;
int (*p_join)(const char *, const char *, const char *, int) = nullptr;
int (*p_check)(const char *, char *, int) = nullptr;
int (*p_status)(char *, int) = nullptr;
void (*p_stop)() = nullptr;

template <class T> bool Sym(T &f, const char *name) {
    f = reinterpret_cast<T>(reinterpret_cast<void *>(GetProcAddress(g_dll, name)));
    return f != nullptr;
}
bool Load() {
    if (g_tried) return g_dll != nullptr;
    g_tried = true;
    std::string path = g_dir + "LocalOnlineLink.dll";
    g_dll = LoadLibraryA(path.c_str());
    if (g_dll && Sym(p_join, "gta_link_join") && Sym(p_check, "gta_link_check") && Sym(p_status, "gta_link_status") && Sym(p_stop, "gta_link_stop")) return true;
    LOGE("link", "-", "%s: %s (error %lu)", path.c_str(), g_dll ? "an old version" : "not loaded", GetLastError());
    g_loadError = "LocalOnlineLink.dll is missing from the LocalOnline folder.";
    g_dll = nullptr;
    return false;
}
void Save() {   // the code, and whether it is in use
    FILE *f = std::fopen((g_dir + "invite.txt").c_str(), "wb");
    if (!f) { LOGE("link", "-", "invite.txt cannot be written"); return; }
    std::fprintf(f, "%s\r\nuse=%d\r\n", g_code.c_str(), g_use ? 1 : 0);
    std::fclose(f);
}
}  // namespace

void Init(const std::string &dir) {
    g_dir = dir;
    FILE *f = std::fopen((dir + "invite.txt").c_str(), "rb");
    if (!f) return;
    char b[4096];
    size_t n = std::fread(b, 1, sizeof b - 1, f);
    std::fclose(f);
    b[n] = 0;
    std::string t(b);   // ours, or a chat message the player pasted into the file
    if (!Load()) return;
    char code[256];
    if (!p_check(t.c_str(), code, sizeof code)) { LOGW("link", "-", "invite.txt: %s", code); return; }
    g_code = code;
    g_use = t.find("use=0") == std::string::npos;
}
bool Installed() { return Load(); }
bool HasInvite() { return !g_code.empty(); }
bool Use() { return g_use && HasInvite(); }
void SetUse(bool on) {
    if (on == g_use) return;
    g_use = on;
    if (!on) Stop();
    Save();
}
bool TakeInvite(const std::string &text, std::string &error) {
    if (!Load()) { error = g_loadError; return false; }
    char code[256];
    if (!p_check(text.c_str(), code, sizeof code)) { error = code; return false; }
    if (g_code != code) Stop();
    g_code = code;
    g_use = true;
    Save();
    LOGI("link", "-", "invite taken: server %s", ServerId().c_str());
    return true;
}
bool PasteInvite(std::string &error) {
    std::string t;
    if (OpenClipboard(nullptr)) {
        if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) {
            if (const wchar_t *w = static_cast<const wchar_t *>(GlobalLock(h))) {
                size_t max = GlobalSize(h) / sizeof(wchar_t);
                for (size_t i = 0; i < max && w[i] && t.size() < 4000; ++i) t += w[i] < 128 ? (char)w[i] : ' ';   // a code is plain ASCII
                GlobalUnlock(h);
            }
        }
        CloseClipboard();
    }
    if (t.empty()) { error = "Nothing copied: copy the invite code first."; return false; }
    return TakeInvite(t, error);
}
std::string ServerId() { return g_code.size() > 16 ? g_code.substr(5, 6) + g_code.substr(12, 4) : ""; }   // "GTAO-XXXXXX-XXXXXX-...": the host's key
int Start(const std::string &playerName) {
    if (g_port) return g_port;
    if (!HasInvite() || !Load()) return 0;
    g_port = p_join(g_code.c_str(), playerName.c_str(), (g_dir + "link.key").c_str(), 9999);
    LOGI("link", playerName.c_str(), "joining server %s: local port %d %s", ServerId().c_str(), g_port, g_port ? "" : Get().text.c_str());
    return g_port;
}
void Stop() {
    if (g_dll && g_port) { p_stop(); LOGI("link", "-", "stopped"); }
    g_port = 0;
}
Status Get() {
    Status s;
    if (!g_dll) { s.text = g_loadError; return s; }
    char b[512] = {0};
    p_status(b, sizeof b);
    int direct = 0, at = 0;
    if (std::sscanf(b, "%d\t%d\t%d\t%d\t%n", &s.phase, &s.rtt, &direct, &s.webPort, &at) >= 4 && at) s.text = b + at;
    s.direct = direct != 0;
    return s;
}
std::string Line() {
    Status s = Get();
    if (s.phase == 2) return "Invite: connected, " + std::to_string(s.rtt) + " ms, " + (s.direct ? "direct" : "through a relay");
    if (s.phase == 3) return s.text;
    return s.text.empty() ? "Invite: connecting..." : "Invite: " + s.text;
}

}  // namespace link
