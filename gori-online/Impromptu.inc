// ---------------------------------------------------------------- Impromptu Race (Online's interaction menu): challenge a player who
// is close, both at the wheel, to be the first at your waypoint or at a place the game picks. $100 each, the winner takes it all.
// Player messages between the two games (Buzzer.inc hands them over): riq name|x|y|z (challenge), ria (accepted), rin (declined),
// rig (start counting), rif ms (arrived after ms), rix (called off).
enum { IP_NONE, IP_ASKED, IP_INVITED, IP_COUNT, IP_RUN, IP_DONE };
static struct { int phase = IP_NONE, until = 0, start = 0, movie = 0, last = -1, mine = -1, theirs = -1, blip = 0, doneAt = 0; unsigned other = 0; std::string name; Vec3 to{}; } g_ip;
static const int IP_FEE = 100;
static bool g_ipRandom = false;

static void IpSend(const char *kind, const std::string &text) { if (LO().sendPlayerMessage) LO().sendPlayerMessage(g_ip.other, kind, text.c_str()); }
static bool IpDriving() { int v = MyVehicle(); return InAnyVehicle() && Exists(v) && N<int>(N_GET_PED_IN_VEHICLE_SEAT, v, -1, 0) == Me(); }
static void IpEnd() {
    RemoveBlip(g_ip.blip);
    if (g_ip.movie) N(N_SET_SCALEFORM_MOVIE_AS_NO_LONGER_NEEDED, &g_ip.movie);
    g_ip = {};
}
static bool IpRoad(float x, float y, float z, Vec3 &out) { return NB(N<int>(N_GET_CLOSEST_VEHICLE_NODE, x, y, z, &out, 1, 3.f, 0.f)); }
static void IpAsk(unsigned id, const std::string &name) {
    Vec3 p = Pos(Me()), to{};
    int wp = N<int>(N_GET_FIRST_BLIP_INFO_ID, 8);
    if (!g_ipRandom) {
        if (!NB(N<int>(N_DOES_BLIP_EXIST, wp))) { Notify("Set a waypoint on the map first, or choose a random destination."); return; }
        Vec3 w = N<Vec3>(N_GET_BLIP_INFO_ID_COORD, wp);
        if (!IpRoad(w.x, w.y, w.z, to)) return;
    } else {
        bool ok = false;
        for (int k = 0; k < 12 && !ok; ++k) {
            float a = Rand(360) * 0.0174533f, r = 1200.f + Rand(1800);
            ok = IpRoad(p.x + std::cos(a) * r, p.y + std::sin(a) * r, p.z, to) && std::hypot(to.x - p.x, to.y - p.y) > 900.f;
        }
        if (!ok) { Notify("No destination was found from here."); return; }
    }
    if (std::hypot(to.x - p.x, to.y - p.y) < 300.f) { Notify("The destination is too close."); return; }
    IpEnd();
    g_ip.phase = IP_ASKED; g_ip.other = id; g_ip.name = name; g_ip.to = to; g_ip.until = Now() + 30000;
    char b[96]; std::snprintf(b, sizeof b, "|%.1f|%.1f|%.1f", to.x, to.y, to.z);
    IpSend("riq", g_myName + b);
    Notify("You challenged ~b~" + name + "~s~ to an Impromptu Race.");
}
static void IpCount() {
    { PayWhat what("impromptu race"); Pay(IP_FEE); }
    g_ip.phase = IP_COUNT; g_ip.start = Now() + 5000;
    g_ip.movie = N<int>(N_REQUEST_SCALEFORM_MOVIE, "COUNTDOWN");
    g_ip.blip = CoordBlip(g_ip.to, 38, 0, "Finish", false);
    N(N_SET_BLIP_ROUTE, g_ip.blip, 1);
}
static void IpMessage(unsigned from, const std::string &kind, const std::string &text) {
    auto a = Split(text, '|');
    if (kind == "riq" && a.size() >= 4) {
        if (g_ip.phase != IP_NONE || !Freemode() || InActivity() || !IpDriving()) { if (LO().sendPlayerMessage) LO().sendPlayerMessage(from, "rin", "busy"); return; }
        g_ip.phase = IP_INVITED; g_ip.other = from; g_ip.name = a[0]; g_ip.until = Now() + 25000;
        g_ip.to = V3((float)std::atof(a[1].c_str()), (float)std::atof(a[2].c_str()), (float)std::atof(a[3].c_str()));
        Notify("~b~" + a[0] + "~s~ challenges you to an Impromptu Race.");
        return;
    }
    if (from != g_ip.other) return;
    if (kind == "ria" && g_ip.phase == IP_ASKED) { IpSend("rig", ""); IpCount(); }
    else if (kind == "rig" && g_ip.phase == IP_INVITED) IpCount();
    else if (kind == "rin" && g_ip.phase == IP_ASKED) { Notify("~b~" + g_ip.name + "~s~ declined the Impromptu Race."); IpEnd(); }
    else if (kind == "rif" && (g_ip.phase == IP_RUN || g_ip.phase == IP_DONE)) g_ip.theirs = std::max(0, std::atoi(text.c_str()));
    else if (kind == "rix" && g_ip.phase >= IP_COUNT) { Notify("~b~" + g_ip.name + "~s~ left the Impromptu Race."); if (g_ip.mine < 0) g_ip.mine = 0; g_ip.theirs = 1 << 30; g_ip.phase = IP_DONE; g_ip.doneAt = Now(); }
}
static void IpTick() {
    if (g_ip.phase == IP_NONE) return;
    if (g_ip.phase == IP_ASKED) { if (Now() > g_ip.until) { Notify("~b~" + g_ip.name + "~s~ did not answer."); IpEnd(); } return; }
    if (g_ip.phase == IP_INVITED) {
        if (Now() > g_ip.until || !IpDriving()) { IpSend("rin", ""); IpEnd(); return; }
        if (!g_menuOpen) Help("~b~" + g_ip.name + "~s~ challenges you to an Impromptu Race for " + Money(IP_FEE) + ". Press ~INPUT_CONTEXT~ to accept or ~INPUT_VEH_DUCK~ to decline.");
        if (JustPressed(51)) { IpSend("ria", ""); g_ip.until = Now() + 8000; }
        else if (JustPressed(73)) { IpSend("rin", ""); IpEnd(); }
        return;
    }
    if (g_ip.phase == IP_DONE) {   // the other's time may still be on its way
        if (g_ip.theirs < 0 && Now() - g_ip.doneAt < 700) return;
        bool won = g_ip.theirs < 0 || g_ip.mine <= g_ip.theirs;
        if (won) { AddCash(IP_FEE * 2); GiveRP(200, "Impromptu Race"); Shard("~y~WINNER", "You beat " + g_ip.name + " and won " + Money(IP_FEE * 2) + "."); }
        else Shard("~r~LOSER", g_ip.name + " won the Impromptu Race.");
        Log("impromptu: %s, mine %d ms, theirs %d ms", won ? "won" : "lost", g_ip.mine, g_ip.theirs);
        IpEnd();
        return;
    }
    if (InActivity() || Dead(Me()) || !YouActive()) { IpSend("rix", ""); Notify("You left the Impromptu Race."); IpEnd(); return; }
    int left = g_ip.start - Now(), n = left > 3000 ? -1 : left > 0 ? left / 1000 + 1 : 0;
    if (n != g_ip.last && n >= 0 && NB(N<int>(N_HAS_SCALEFORM_MOVIE_LOADED, g_ip.movie))) {
        g_ip.last = n;
        N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, g_ip.movie, "SET_MESSAGE");
        N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_TEXTURE_NAME_STRING, n ? std::to_string(n).c_str() : "GO");
        for (int c : {n ? 240 : 114, n ? 200 : 204, n ? 80 : 114}) N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, c);
        N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_BOOL, 1);
        N(N_END_SCALEFORM_MOVIE_METHOD);
        Sound(n ? "3_2_1" : "GO", "HUD_MINI_GAME_SOUNDSET");
    }
    if (g_ip.last >= 0 && left > -1500) N(N_DRAW_SCALEFORM_MOVIE_FULLSCREEN, g_ip.movie, 255, 255, 255, 255, 0);
    if (left > 0) { N(N_DISABLE_CONTROL_ACTION, 0, 71, 1); N(N_DISABLE_CONTROL_ACTION, 0, 72, 1); N(N_SET_VEHICLE_HANDBRAKE, MyVehicle(), 1); }
    else if (g_ip.phase == IP_COUNT) { g_ip.phase = IP_RUN; N(N_SET_VEHICLE_HANDBRAKE, MyVehicle(), 0); }
    Vec3 p = Pos(Me());
    float d = std::hypot(p.x - g_ip.to.x, p.y - g_ip.to.y);
    N(N_DRAW_MARKER, 1, g_ip.to.x, g_ip.to.y, g_ip.to.z - 1.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 16.f, 16.f, 4.f, 240, 200, 80, 110, 0, 0, 2, 0, 0, 0, 0);
    N(N_DRAW_MARKER, 4, g_ip.to.x, g_ip.to.y, g_ip.to.z + 6.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 3.f, 3.f, 3.f, 240, 200, 80, 180, 0, 1, 2, 0, 0, 0, 0);
    auto dist = [](float m) { char b[24]; if (m >= 1000.f) std::snprintf(b, sizeof b, "%.1f km", m / 1000.f); else std::snprintf(b, sizeof b, "%d m", (int)m); return std::string(b); };
    int ped = LO().getPlayerPed ? LO().getPlayerPed(g_ip.other) : 0;
    if (Exists(ped)) { Vec3 q = Pos(ped); RaceBar(0, g_ip.name, dist(std::hypot(q.x - g_ip.to.x, q.y - g_ip.to.y))); }
    RaceBar(1, "DISTANCE", dist(d));
    Subtitle("Be the first at the ~y~finish~s~.", 100);
    if (g_ip.phase != IP_RUN) return;
    if (d < 9.f && std::fabs(p.z - g_ip.to.z) < 12.f) { g_ip.mine = Now() - g_ip.start; IpSend("rif", std::to_string(g_ip.mine)); }
    if (g_ip.mine >= 0 || g_ip.theirs >= 0) { if (g_ip.mine < 0) g_ip.mine = 1 << 30; g_ip.phase = IP_DONE; g_ip.doneAt = Now(); }
}
static bool ImpromptuMenu(const Frame &f, std::string &title, std::string &sub, std::vector<Item> &items) {
    if ((int)f.id != 1234) return false;
    title = "Interaction Menu"; sub = "IMPROMPTU RACE";
    items.push_back({"Destination", g_ipRandom ? "< Random >" : "< Waypoint >", "Where the race ends.", nullptr, nullptr, [](int) { g_ipRandom = !g_ipRandom; }});
    int n = 0;
    for (auto &p : PlayersHere()) {
        int ped = LO().getPlayerPed ? LO().getPlayerPed(p.first) : 0;
        if (!Exists(ped) || Dist(Pos(ped), Pos(Me())) > 100.f) continue;
        ++n;
        items.push_back({p.second, "", "Challenge this player: " + Money(IP_FEE) + " each, the winner takes it all.", [p] {
            if (!IpDriving()) { Notify("You need to be driving a vehicle."); return; }
            CloseMenu(); IpAsk(p.first, p.second);
        }});
    }
    if (!n) items.push_back({"No Players in Range", "", "Another player has to be within 100 meters.", nullptr});
    return true;
}
