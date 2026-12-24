// ---------------------------------------------------------------- a job's photo, on its card, as Rockstar's jobs have
// GTA Online downloads each job's photo from Rockstar's cloud; ours were taken in the game by `jobphotos` (below) and are in
// the pack as 24 texture dictionaries gjp_00..gjp_23 (scripts/jobphotos: from the pictures to the .ytd). A job's picture is
// the texture named by the hash of its title (a race: its file), in the dictionary that hash gives, so nothing lists them.
static std::string JobPhotoIdOf(const std::string &key, const std::string &title) {   // key: "r,<class>,<file>" or "r,<file>" for a race
    std::string s = title;
    if (key.size() > 2 && key[0] == 'r') {
        size_t i = 2; while (i < key.size() && std::isdigit((unsigned char)key[i])) ++i;
        s = i > 2 && i < key.size() && key[i] == ',' ? key.substr(i + 1) : key.substr(2);
    }
    char b[16]; std::snprintf(b, sizeof b, "%08x", Joaat(s.c_str())); return b;
}
static int g_slowMs = 0;       // test: `slow`
static bool g_jpOn = false;   // the photographer is at work (JobPhotos.inc)
static const int JP_DICTS = 24;
static std::string JobPhotoDict(const std::string &id) { char b[16]; std::snprintf(b, sizeof b, "gjp_%02d", (int)(std::strtoul(id.c_str(), nullptr, 16) % JP_DICTS)); return b; }
static std::map<std::string, int> g_jpAsked;   // dictionary -> last use
// 1: its dictionary and it are there (txd, tex); 0: still loading; -1: this job has no photo
static int JobPhoto(const std::string &id, std::string &txd, std::string &tex) {
    txd.clear(); tex.clear();
    if (id.empty()) return -1;
    static std::set<std::string> none;
    if (none.count(id)) return -1;
    std::string d = JobPhotoDict(id);
    bool first = !g_jpAsked.count(d);
    static std::map<std::string, int> since;
    if (first) since[d] = Now();
    g_jpAsked[d] = Now();
    if (!NB(N<int>(N_HAS_STREAMED_TEXTURE_DICT_LOADED, d.c_str()))) {
        N(N_REQUEST_STREAMED_TEXTURE_DICT, d.c_str(), 0);
        return Now() - since[d] > 8000 ? -1 : 0;   // the pack has none
    }
    if (N<Vec3>(N_GET_TEXTURE_RESOLUTION, d.c_str(), id.c_str()).x < 32.f) { none.insert(id); return -1; }
    txd = d; tex = id;
    return 1;
}
static void JobPhotoTick() {   // the ones nobody has shown for a while go
    static int at = 0;
    if (g_jpAsked.empty() || Now() - at < 5000) return;
    at = Now();
    for (auto it = g_jpAsked.begin(); it != g_jpAsked.end();)
        if (Now() - it->second > 60000) { N(N_SET_STREAMED_TEXTURE_DICT_AS_NO_LONGER_NEEDED, it->first.c_str()); it = g_jpAsked.erase(it); } else ++it;
}
