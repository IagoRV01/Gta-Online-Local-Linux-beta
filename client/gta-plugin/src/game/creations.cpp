#include "game/creations.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <deque>
#include <fstream>
#include <map>
#include <sstream>

#include "common/log.h"
#include "game/net_client.h"
#include "game/session.h"

namespace creations {
namespace {
std::map<std::string, proto::CreationInfo> g_list;   // what the server has
std::map<std::string, proto::CreationInfo> g_disk;   // what we hold (GoriOnline\Created\index.txt)
std::deque<std::string> g_want;
std::string g_result, g_waiting;
unsigned long long g_waitingSince = 0;
uint32_t g_login = 0;
bool g_read = false;

std::string Dir() {   // next to GTA5.exe
    char p[MAX_PATH]; GetModuleFileNameA(nullptr, p, sizeof p);
    std::string s = p;
    return s.substr(0, s.find_last_of("\\/") + 1) + "GoriOnline\\";
}
std::string FileOf(const proto::CreationInfo &c) { return Dir() + (c.kind == "race" ? "Races\\" : "Created\\") + "created-" + c.id + ".xml"; }
void ReadIndex() {
    g_read = true;
    std::ifstream f(Dir() + "Created\\index.txt");
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream in(line); proto::CreationInfo c; std::string rev;
        std::getline(in, c.id, '|'); std::getline(in, c.kind, '|'); std::getline(in, c.title, '|'); std::getline(in, c.author, '|'); std::getline(in, rev, '|');
        c.rev = (uint32_t)std::strtoul(rev.c_str(), nullptr, 10);
        if (proto::CreationIdOk(c.id) && proto::CreationKindOk(c.kind) && GetFileAttributesA(FileOf(c).c_str()) != INVALID_FILE_ATTRIBUTES) g_disk[c.id] = c;
    }
}
void WriteIndex() {
    CreateDirectoryA(Dir().c_str(), nullptr); CreateDirectoryA((Dir() + "Created").c_str(), nullptr); CreateDirectoryA((Dir() + "Races").c_str(), nullptr);
    std::ofstream f(Dir() + "Created\\index.txt", std::ios::trunc);
    for (auto &kv : g_disk) f << kv.second.id << '|' << kv.second.kind << '|' << kv.second.title << '|' << kv.second.author << '|' << kv.second.rev << '\n';
}
void SendId(proto::MsgType t, const std::string &id) { wire::Writer w; proto::PutId(w, t, id); net::SendEvent(w); }
}  // namespace

void Frame() {
    if (!net::Connected()) { g_login = 0; g_waiting.clear(); return; }
    if (g_login != net::Logins()) {
        g_login = net::Logins();
        g_want.clear(); g_waiting.clear();
        wire::Writer w; proto::PutHeader(w, proto::MsgType::CreationListRequest); net::SendEvent(w);
    }
    if (!g_waiting.empty() && GetTickCount64() - g_waitingSince > 15000) g_waiting.clear();   // no answer: on with the next
    if (g_waiting.empty() && !g_want.empty()) {
        g_waiting = g_want.front(); g_want.pop_front(); g_waitingSince = GetTickCount64();
        SendId(proto::MsgType::CreationRequest, g_waiting);
    }
}
void OnList(const proto::CreationListMsg &m) {
    if (!g_read) ReadIndex();
    g_list.clear(); g_want.clear();
    for (auto c : m.list) {
        if (!proto::CreationKindOk(c.kind)) continue;
        for (std::string *s : {&c.title, &c.author}) for (char &ch : *s) if (ch == '|' || (unsigned char)ch < 32) ch = ' ';
        g_list[c.id] = c;
        auto it = g_disk.find(c.id);
        if ((it == g_disk.end() || it->second.rev != c.rev) && c.id != g_waiting) g_want.push_back(c.id);
    }
    bool changed = false;
    for (auto it = g_disk.begin(); it != g_disk.end();)
        if (!g_list.count(it->first)) { DeleteFileA(FileOf(it->second).c_str()); it = g_disk.erase(it); changed = true; } else ++it;   // deleted by its author
    if (changed) WriteIndex();
    LOGI("creator", "-", "%d published jobs, %d to fetch", (int)g_list.size(), (int)g_want.size());
}
void OnData(const proto::CreationDataMsg &m) {
    if (g_waiting == m.id) g_waiting.clear();
    auto it = g_list.find(m.id);
    if (it == g_list.end()) return;
    proto::CreationInfo c = it->second; c.rev = m.rev;
    WriteIndex();   // the folders
    std::ofstream f(FileOf(c), std::ios::binary | std::ios::trunc);
    f.write(m.data.data(), (std::streamsize)m.data.size()); f.close();
    if (!f) { LOGW("creator", "-", "could not write %s", FileOf(c).c_str()); return; }
    g_disk[c.id] = c;
    WriteIndex();
    LOGI("creator", "-", "got %s \"%s\" by %s (rev %u)", c.kind.c_str(), c.title.c_str(), c.author.c_str(), c.rev);
}
void OnResult(const proto::CreationResultMsg &m) { g_result = std::to_string((int)m.ok) + "|" + m.id + "|" + m.reason; LOGI("creator", "-", "server: %s", g_result.c_str()); }
bool Publish(const std::string &id, const std::string &kind, const std::string &title, const std::string &data) {
    if (!net::Connected() || !proto::CreationIdOk(id) || !proto::CreationKindOk(kind) || data.size() > proto::kMaxCreationData) return false;
    g_result.clear();
    wire::Writer w; proto::Put(w, proto::CreationPublishMsg{id, kind, title.substr(0, proto::kMaxCreationTitle), data}); net::SendEvent(w);
    return true;
}
bool Delete(const std::string &id) {
    if (!net::Connected() || !proto::CreationIdOk(id)) return false;
    g_result.clear(); SendId(proto::MsgType::CreationDelete, id);
    return true;
}
std::string ListText() {
    std::string out, me = session::DisplayName();
    for (auto &kv : g_list) { const auto &c = kv.second; out += c.id + "|" + c.kind + "|" + c.title + "|" + c.author + "|" + std::to_string(c.rev) + (c.author == me ? "|1\n" : "|0\n"); }
    return out;
}
std::string TakeResult() { std::string s; s.swap(g_result); return s; }
}  // namespace creations
