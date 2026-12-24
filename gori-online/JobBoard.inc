// ---------------------------------------------------------------- a job's results board (like GTA Online's leaderboard)
// The job's name, a line under it, a header in the job's colour and a row for each player, yours highlighted: the same
// layout as the lobby's results (Corona.inc). Columns as fm_race_controler.c's: POSITION, then the job's own (a race:
// VEHICLE, BEST LAP, TOTAL TIME, RP, CASH). A column is its name and its centre, as a fraction of the board's width.
struct JobBoardRow { std::vector<std::string> cells; bool me = false; };
static const int JB_RACE[3] = {197, 44, 132}, JB_VERSUS[3] = {178, 40, 40}, JB_SURVIVAL[3] = {72, 140, 60};
// the leaderboard's own art (MPLeaderboard, MPRankBadge): a picture over each column, the player's portrait, their color and rank
struct JbWho { unsigned id = 0; int ped = 0, shot = 0, rank = 0; };
static std::map<std::string, JbWho> g_jbWho; static int g_jbSeen = 0;
static const int JB_COLOURS[8][3] = {{93, 182, 229}, {194, 80, 80}, {132, 102, 226}, {240, 200, 80}, {114, 204, 114}, {234, 153, 28}, {203, 54, 148}, {164, 76, 242}};
static void JbForget() { for (auto &p : g_jbWho) if (p.second.shot) N(N_UNREGISTER_PEDHEADSHOT, p.second.shot); g_jbWho.clear(); }
static void JbPeople() {   // once per board: who is who
    JbForget();
    if (g_myName.empty() && LO().getPlayerName) { char b[64] = {0}; LO().getPlayerName(b, sizeof b); g_myName = b; }
    JbWho me; me.ped = Me(); me.rank = LevelOf(g_rp);
    g_jbWho["You"] = me;
    if (!LO().getPlayers) return;
    std::vector<char> buf(8192); LO().getPlayers(buf.data(), (int)buf.size());
    for (auto &line : Split(std::string(buf.data()), '\n')) {
        auto f = Split(line, '|');
        if (f.size() < 3) continue;
        JbWho w; w.id = (unsigned)std::strtoul(f[0].c_str(), nullptr, 10); w.rank = std::atoi(f[2].c_str());
        g_jbWho[f[1]] = w;
    }
}
static const char *JbIcon(const std::string &c) {
    static const struct { const char *name, *icon; } I[] = {{"KILLS", "kills"}, {"WRECKS", "kills"}, {"DEATHS", "deaths"}, {"TIMES WRECKED", "deaths"}, {"K/D RATIO", "kd"}, {"RP", "xp"}, {"CASH", "cash"},
        {"BEST LAP", "lap"}, {"TOTAL TIME", "time"}, {"TIME", "time"}, {"VEHICLE", "car"}, {"WAVES", "star"}, {"YOUR POINTS", "points"}, {"POINTS", "points"}, {"SCORE", "points"}, {"BOTS", "players"},
        {"LIVES LEFT", "deaths"}, {"AP TOTAL", "xp"}, {"ROUNDS SURVIVED", "star"}, {"CHECKPOINTS", "position"}, {"POSITION", "position"}, {"PLAYER", "position"}};
    for (auto &i : I) if (c == i.name) return i.icon;
    return nullptr;
}
static void JobBoard(const std::string &title, const std::string &sub, const int *colour, const std::vector<std::pair<std::string, float>> &cols,
                     const std::vector<JobBoardRow> &rows, int cashCol = -1) {
    N(N_HIDE_HUD_AND_RADAR_THIS_FRAME);
    if (Now() - g_jbSeen > 1500) JbPeople();
    g_jbSeen = Now();
    N(N_REQUEST_STREAMED_TEXTURE_DICT, "MPLeaderboard", 0); N(N_REQUEST_STREAMED_TEXTURE_DICT, "MPRankBadge", 0);
    const bool art = NB(N<int>(N_HAS_STREAMED_TEXTURE_DICT_LOADED, "MPLeaderboard")), globe = NB(N<int>(N_HAS_STREAMED_TEXTURE_DICT_LOADED, "MPRankBadge"));
    const float L = 0.2f, w = 0.6f, rowH = 0.0417f, asp = 0.5625f, name = 0.235f;   // name: the player's own part of the row
    float y = 0.215f;
    Rect(0.5f, 0.5f, 1.f, 1.f, 0, 0, 0, 120);
    // the job's name on its color
    Rect(L + w / 2, y - 0.043f, w, 0.082f, 0, 0, 0, 215);
    Rect(L + w / 2, y - 0.0835f, w, 0.004f, colour[0], colour[1], colour[2], 255);
    Text(title, L + 0.008f, y - 0.080f, title.size() > 34 ? 0.62f : 0.8f, 4, 255, 255, 255, 255, 1);
    if (!sub.empty()) Text(sub, L + 0.0085f, y - 0.032f, 0.33f, 0, 220, 220, 220, 255, 1);
    y += 0.002f;
    auto centre = [&](size_t c) {   // the columns share what is right of the names
        float first = cols.size() > 1 ? cols[1].second : 0.f, last = cols.back().second, k = cols.size() > 2 && last > first ? (cols[c].second - first) / (last - first) : 0.5f;
        float a = L + name + 0.036f, b = L + w - 0.036f;
        return a + (b - a) * k;
    };
    Rect(L + w / 2, y + 0.0165f, w, 0.033f, colour[0], colour[1], colour[2], 235);
    for (size_t c = 0; c < cols.size(); ++c) {
        const char *ic = c ? JbIcon(cols[c].first) : nullptr;
        if (!c) Text("PLAYERS  " + std::to_string(rows.size()), L + 0.008f, y + 0.0045f, 0.32f, 0, 255, 255, 255, 255, 1);
        else if (ic && art) N(N_DRAW_SPRITE, "MPLeaderboard", (std::string("Leaderboard_") + ic + "_Icon").c_str(), centre(c), y + 0.0165f, 0.036f * asp, 0.036f, 0.f, 255, 255, 255, 255, 0, 0);
        else Text(cols[c].first, centre(c), y + 0.006f, 0.27f, 0, 255, 255, 255, 255, 0);
    }
    y += 0.036f;
    int n = 0;
    for (const JobBoardRow &r : rows) {
        const int *pc = JB_COLOURS[r.me ? 0 : 1 + n % 7];
        std::string who = r.cells.empty() ? "" : r.cells[0], pos = std::to_string(n + 1);
        size_t cut = who.find("   ");
        if (cut != std::string::npos) { pos = who.substr(0, cut); who = who.substr(cut + 3); while (!pos.empty() && !isdigit((unsigned char)pos.back())) pos.pop_back(); }
        auto it = g_jbWho.find(r.me ? "You" : who);
        if (r.me && !g_myName.empty()) who = g_myName;
        float mid = y + rowH / 2, ph = rowH * asp, x = L;
        Rect(x + ph / 2, mid, ph, rowH, 0, 0, 0, 235);   // the position
        Text(pos, x + ph / 2, mid - 0.0165f, 0.45f, 4, 255, 255, 255, 255, 0);
        x += ph;
        Rect(x + ph / 2, mid, ph, rowH, pc[0] / 2, pc[1] / 2, pc[2] / 2, 235);   // the portrait
        if (it != g_jbWho.end()) {
            JbWho &p = it->second;
            if (!p.ped && p.id && LO().getPlayerPed) p.ped = LO().getPlayerPed(p.id);
            if (p.ped && !p.shot && Exists(p.ped)) p.shot = N<int>(N_REGISTER_PEDHEADSHOT, p.ped);
            if (p.shot && NB(N<int>(N_IS_PEDHEADSHOT_READY, p.shot)) && NB(N<int>(N_IS_PEDHEADSHOT_VALID, p.shot))) {
                const char *t = N<const char *>(N_GET_PEDHEADSHOT_TXD_STRING, p.shot);
                if (t) N(N_DRAW_SPRITE, t, t, x + ph / 2, mid, ph, rowH, 0.f, 255, 255, 255, 255, 0, 0);
            }
        }
        x += ph;
        float nw = L + name - x;
        Rect(x + nw / 2, mid, nw, rowH, pc[0], pc[1], pc[2], r.me ? 255 : 205);   // the name on the player's color
        Text(who.size() > 20 ? who.substr(0, 19) + "." : who, x + 0.006f, mid - 0.0145f, 0.38f, 0, 255, 255, 255, 255, 1);
        if (it != g_jbWho.end() && it->second.rank > 0 && globe) {
            float gx = L + name - 0.0135f, gh = 0.036f;
            N(N_DRAW_SPRITE, "MPRankBadge", "globe_bg", gx, mid, gh * asp, gh, 0.f, 0, 0, 0, 200, 0, 0);
            N(N_DRAW_SPRITE, "MPRankBadge", "globe", gx, mid, gh * asp, gh, 0.f, 93, 182, 229, 255, 0, 0);
            Text(std::to_string(it->second.rank), gx, mid - 0.0115f, it->second.rank > 99 ? 0.24f : 0.29f, 4, 255, 255, 255, 255, 0);
        }
        x = L + name;
        Rect(x + (L + w - x) / 2, mid, L + w - x, rowH, r.me ? 40 : 0, r.me ? 40 : 0, r.me ? 40 : 0, r.me ? 215 : 185);
        for (size_t c = 1; c < cols.size() && c < r.cells.size(); ++c) {
            bool cash = (int)c == cashCol && r.cells[c] != "-";
            Text(r.cells[c], centre(c), mid - 0.0125f, 0.33f, 0, cash ? 114 : 255, cash ? 204 : 255, cash ? 114 : 255, 255, 0);
        }
        y += rowH + 0.0022f; ++n;
    }
}
