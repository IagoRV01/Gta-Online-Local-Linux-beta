// ---------------------------------------------------------------- the pause menu's ONLINE tab
// LocalOnline opens GTA Online's own pause menu (FE_MENU_VERSION_MP_PAUSE) for the freemode character. Its ONLINE tab is
// filled by a script in GTA Online (pausemenu_multiplayer.c: Jobs, Players, Options, Leave...); that script can't run here,
// so this does its part, on the same page and with the same calls: two lists side by side and the job's details card.
// The lists are a stack: the one in use is in the first column at the top level, in the second one below that.
struct PoItem {
    FeRow row; std::string desc;
    std::function<void()> act;                      // Select
    std::function<std::vector<PoItem>()> sub;       // opens another list
    std::function<CoronaDef()> card;                // the job's details, at the right
};
struct PoLevel { std::vector<PoItem> items; int sel = 0; std::function<std::vector<PoItem>()> build; };
static struct {
    bool front = false;                             // the ONLINE tab, as the menu has it
    bool on = false, taken = false;                 // the tab is in front; the lists have the input (else the tabs)
    int pic = -1; std::string picId;                // the card's photo: 0 while it loads
    int openedAt = 0, fills = 0, releaseAt = 0, closeAt = 0;
    std::vector<PoLevel> stack;
} g_po;
static void TogglePassive();
static const int PO_MENU = 1064, PO_VISIBLE = 16;

static PoItem PoSub(const std::string &label, const std::string &desc, std::function<std::vector<PoItem>()> sub, const std::string &value = "") {
    PoItem i; i.row.label = label; i.row.value = value; i.desc = desc; i.sub = sub; return i;
}
static PoItem PoAct(const std::string &label, const std::string &desc, std::function<void()> act, const std::string &value = "") {
    PoItem i; i.row.label = label; i.row.value = value; i.desc = desc; i.act = act; return i;
}
static void PoClose() { if (g_po.taken) Fe("SET_DIMMABLE", {CelB(true)}); if (g_po.taken) N(N_RELEASE_CONTROL_OF_FRONTEND); if (NB(N<int>(N_IS_PAUSE_MENU_ACTIVE))) N(N_SET_FRONTEND_ACTIVE, 0); g_po.on = false; g_po.taken = false; }
static PoItem PoJob(const std::string &name, std::function<CoronaDef()> card, std::function<void()> open) {   // a job: its card, and Select starts its lobby
    PoItem i; i.row.label = name; i.card = card; i.desc = "Start this Job's lobby.";
    i.act = [open] {
        if (g_mActive || InActivity()) { Notify("~r~Finish your current job first."); return; }
        PoClose(); Wait(500); open();
    };
    return i;
}
static std::vector<PoItem> PoRaces(const std::string &type) {
    std::vector<PoItem> v;
    for (int i = 0; i < (int)g_raceList.size(); ++i) {
        std::string t = g_raceList[i].type.empty() ? "Community Race" : g_raceList[i].type;
        if (t == type) v.push_back(PoJob(g_raceList[i].name, [i] { return RaceCorona(i); }, [i] { OpenRaceCorona(i); }));
    }
    return v;
}
// the pause menu's Creator page: a new one, or one of yours
static std::vector<PoItem> PoCreator() {
    std::vector<PoItem> v;
    auto make = [](int kind) { return [kind] { PoClose(); Wait(400); JcState j; j.kind = kind; JcStart(j); }; };
    v.push_back(PoAct("Create a Race", "Checkpoints, a starting grid and any props you like, anywhere on the map.", make(JK_RACE)));
    v.push_back(PoAct("Create a Deathmatch", "A play area with start points, weapons and props.", make(JK_DM)));
    v.push_back(PoAct("Create a Survival", "A place to defend, and where the enemies come from.", make(JK_SV)));
    v.push_back(PoSub("Load", "The jobs you have been working on.", [] {
        std::vector<PoItem> l; auto made = JobsMade();
        for (const std::string &file : ListUtf8(JcDir() + "*.xml")) {
            std::string id = file.substr(0, file.size() - 4), s; if (!ReadUtf8File(JcDir() + file, s)) continue;
            int kind = s.find("<Survival>") != std::string::npos ? JK_SV : s.find("<Deathmatch>") != std::string::npos ? JK_DM : JK_RACE; std::string name = XmlInner(s, "Name");
            bool pub = false; for (auto &m : made) if (m.id == id && m.mine) pub = true;
            l.push_back(PoSub(name, XmlInner(s, "Description"), [id, name, pub] {
                std::vector<PoItem> o;
                o.push_back(PoAct("Edit", "Open it in the Creator.", [id] { PoClose(); Wait(400); JcState j; if (JcRead(id, j)) JcStart(j); else Notify("~r~It could not be loaded."); }));
                if (pub) o.push_back(PoAct("Remove from Published", "The other players won't find it any more. You keep it here.", [id, name] {
                    PoClose(); Wait(300); if (!CoronaAsk("", ("Are you sure you want to remove '" + name + "' from your published jobs?").c_str())) return;
                    std::string why; if (LO().deleteCreation(id.c_str()) && JcServer(id, "Removing", why)) { Notify("'" + name + "' is no longer published."); g_raceListAt = g_jobMapsAt = g_wjobsAt = -100000; g_wjobReset = true; } else Notify("~r~" + (why.empty() ? std::string("It could not be removed.") : why)); }));
                o.push_back(PoAct("Delete", pub ? "Remove it from your published jobs first." : "Delete it for good.", pub ? std::function<void()>() : [id, name] {
                    PoClose(); Wait(300); if (CoronaAsk("", ("Are you sure you want to delete '" + name + "'? This can't be undone.").c_str())) { DeleteFileW(Widen(JcDir() + id + ".xml").c_str()); Notify("'" + name + "' deleted."); } }));
                return o;
            }, std::string(JC_KIND[kind]) + (pub ? " - Published" : "")));
        }
        if (l.empty()) l.push_back(PoAct("No saved jobs", "What you make in the Creator is kept here.", nullptr));
        return l; }));
    return v;
}
static std::vector<PoItem> PoCreated() {   // Play Job > Player Created
    std::vector<PoItem> v; std::map<std::string, std::string> who;
    for (auto &m : JobsMade()) who[m.id] = m.author;
    RefreshRaceList();
    for (int i = 0; i < (int)g_raceList.size(); ++i) if (!g_raceList[i].author.empty()) { PoItem p = PoJob(g_raceList[i].name, [i] { return RaceCorona(i); }, [i] { OpenRaceCorona(i); }); p.row.value = "Race"; v.push_back(p); }
    for (int i : JobMapIds(0, false)) { PoItem p = PoJob(DmAt(i).name, [i] { return DmCorona(i); }, [i] { OpenDmCorona(i); }); p.row.value = "Deathmatch"; v.push_back(p); }
    for (int i : JobMapIds(0, true)) { PoItem p = PoJob(SvAt(i).name, [i] { return SvCorona(i); }, [i] { OpenSvCorona(i); }); p.row.value = "Survival"; v.push_back(p); }
    if (v.empty()) v.push_back(PoAct("No Jobs", "Nobody has published a Job yet. Make one in the Creator.", nullptr));
    return v;
}
static std::vector<PoItem> PoPlayJob() {   // Play Job > Rockstar Created
    std::vector<PoItem> v;
    v.push_back(PoSub("Missions", "Your contacts' Jobs.", [] {
        std::vector<PoItem> c;
        for (int k = 0; k < NCONTACTS; ++k) c.push_back(PoSub(CONTACTS[k].name, std::string("Jobs from ") + CONTACTS[k].name + ".", [k] {
            std::vector<PoItem> m;
            int rank = LevelOf(g_rp);
            for (int i = 0; i < CONTACTS[k].count; ++i) {
                PoItem it = PoJob(CONTACTS[k].missions[i].name, [k, i] { return ContactCorona(k, i); }, [k, i] { OpenCorona(ContactCorona(k, i)); });
                if (rank < CONTACTS[k].missions[i].rank) { it.act = nullptr; it.desc = "Unlocks at Rank " + std::to_string(CONTACTS[k].missions[i].rank) + "."; }
                m.push_back(it);
            }
            return m;
        }));
        return c;
    }));
    v.push_back(PoSub("Races", "Races of every kind.", [] {
        RefreshRaceList();
        std::map<std::string, int> types;
        for (auto &r : g_raceList) ++types[r.type.empty() ? "Community Race" : r.type];
        std::vector<PoItem> c;
        for (auto &[t, n] : types) { std::string type = t; c.push_back(PoSub(t + "s", "All the " + t + "s.", [type] { return PoRaces(type); }, std::to_string(n))); }
        return c;
    }));
    v.push_back(PoSub("Survivals", "Ten waves of enemies, up to 4 players.", [] {
        std::vector<PoItem> c;
        for (int i : SvIds()) c.push_back(PoJob(SvAt(i).name, [i] { return SvCorona(i); }, [i] { OpenSvCorona(i); }));
        return c;
    }));
    v.push_back(PoSub("Deathmatches", "Every player for themselves, up to 8 players.", [] {
        std::vector<PoItem> c;
        for (int i : DmIds()) c.push_back(PoJob(DmAt(i).name, [i] { return DmCorona(i); }, [i] { OpenDmCorona(i); }));
        return c;
    }));
    v.push_back(PoSub("Arena War", "Events in the Maze Bank Arena.", [] {
        std::vector<PoItem> c;
        for (int i = 0; i < AWM_COUNT; ++i) c.push_back(PoJob(AW_MODES[i].name, [i] { CoronaDef d = AwCorona(); d.title = AW_MODES[i].name; d.desc = AW_MODES[i].desc; return d; }, [i] { g_awSel[6] = i; OpenAwCorona(); }));
        return c;
    }));
    v.push_back(PoSub("Heists", "Setups and finales with Lester.", [] {
        std::vector<PoItem> c;
        for (int h = 0; h < NHEISTS; ++h) {
            std::string why; bool ok = HeistUnlocked(h, why);
            PoItem it = PoJob(HEISTS[h].name, [h] { return HeistCorona(h, g_heistStage[h]); }, [h] { OpenHeistCorona(h); });
            if (!ok) { it.act = nullptr; it.desc = why; }
            c.push_back(it);
        }
        return c;
    }));
    v.push_back(PoSub("Player Created", "The Jobs the players of this server have made in the Creator.", PoCreated));
    return v;
}
// Quick Join: someone's open lobby of that kind, else one of ours to host
static void PoQuick(int kind) {   // 0 mission, 1 race, 2 deathmatch, 3 survival, -1 any
    if (g_mActive || InActivity()) { Notify("~r~Finish your current job first."); return; }
    PoClose(); Wait(500);
    for (const CoopJob &j : g_coopJobs)
        if (j.host != "you" && j.status == COOP_LOBBY && !CoronaHidden(j.id) && (kind < 0 || j.kind == kind)) { CoopJoin(j.id); return; }
    int k = kind >= 0 ? kind : Rand(CoronaPeers().empty() ? 2 : 4);   // a deathmatch needs players
    if (k == 1) { RefreshRaceList(); if (!g_raceList.empty()) { OpenRaceCorona(Rand((int)g_raceList.size())); return; } }
    if (k == 2) { OpenDmCorona(Rand(NDM_ARENAS)); return; }
    if (k == 3) { OpenSvCorona(Rand(NSV_LOCS)); return; }
    std::vector<std::pair<int, int>> ok;
    for (int c = 0; c < NCONTACTS; ++c) for (int i = 0; i < CONTACTS[c].count; ++i) if (LevelOf(g_rp) >= CONTACTS[c].missions[i].rank) ok.push_back({c, i});
    if (!ok.empty()) { auto p = ok[Rand((int)ok.size())]; OpenCorona(ContactCorona(p.first, p.second)); }
}
static std::vector<PoItem> PoOpenJobs() {   // the other players' lobbies: the invites first
    std::vector<PoItem> v;
    for (const CorInvite &i : g_corInvites) v.push_back(PoAct(i.title, i.host + " invited you to this " + i.type + ".", [i] { PoClose(); Wait(300); CoronaAccept(i); }, "Invite"));
    for (const CoopJob &j : g_coopJobs) {
        if (j.host == "you" || CoronaHidden(j.id) || g_coop.id == j.id) continue;
        bool inv = false;
        for (const CorInvite &i : g_corInvites) if (i.job == j.id) inv = true;
        if (inv) continue;
        unsigned id = j.id; bool lobby = j.status == COOP_LOBBY;
        v.push_back(PoAct(j.title, "Hosted by " + j.host + ". " + std::to_string(j.members + 1) + (j.members ? " players" : " player") + (lobby ? ", in the lobby." : ", in progress."),
                          [id] { PoClose(); Wait(300); CoopJoin(id); }, j.host));
    }
    if (v.empty()) v.push_back(PoAct("No open Jobs", "Nobody in this session has a Job you can join.", nullptr));
    return v;
}
static std::vector<PoItem> PoRecent() {
    std::vector<PoItem> v;
    for (const std::string &key : g_recentJobs) {
        CoronaDef d;
        if (!CoronaFromKey(key, d)) continue;
        v.push_back(PoJob(d.title, [key] { CoronaDef c; CoronaFromKey(key, c); return c; }, [key] { CoronaDef c; if (CoronaFromKey(key, c)) OpenCorona(c); }));
    }
    if (v.empty()) v.push_back(PoAct("No Jobs", "You have not played any Jobs recently.", nullptr));
    return v;
}
static std::vector<PoItem> PoPlayer(unsigned id) {   // what you can do with one of the players
    std::vector<PoItem> v;
    CorPeer who; for (auto &o : CoronaPeers()) if (o.id == id) who = o;
    if (!who.id) { v.push_back(PoAct("Left", "This player is no longer in the session.", nullptr)); return v; }
    auto ped = [id] { int p = LO().getPlayerPed ? LO().getPlayerPed(id) : 0; return p && Exists(p) ? p : 0; };
    if (g_cor.jobOpen) v.push_back(PoAct("Invite to Job", "Send " + who.name + " an invite to your Job.", [who] { CoronaInvite(who); }));
    for (const CoopJob &j : g_coopJobs) if (j.host == who.name && !CoronaHidden(j.id) && g_coop.id != j.id) {
        unsigned job = j.id;
        v.push_back(PoAct("Join Job", who.name + "'s Job: " + j.title + ".", [job] { PoClose(); Wait(300); CoopJoin(job); }, j.title));
    }
    v.push_back(PoAct("Set Waypoint", "Mark where " + who.name + " is on your map.", ped() ? std::function<void()>([ped] { if (int p = ped()) { Vec3 c = Pos(p); N(N_SET_NEW_WAYPOINT, c.x, c.y); } PoClose(); }) : nullptr));
    v.push_back(PoAct("Highlight Player", "Their icon flashes on your radar for a while.", LO().highlightPlayer ? std::function<void()>([id] { LO().highlightPlayer(id, 10000); PoClose(); }) : nullptr));
    v.push_back(PoAct("Rank", who.name + (who.busy ? " is on a Job." : " is in freemode."), nullptr, std::to_string(who.rank)));
    return v;
}
static std::vector<PoItem> PoSpawn() {   // Options > Spawn Location: your homes, or wherever you died
    std::vector<PoItem> v;
    auto set = [](const std::string &name) { g_spawnProp = name; Save(); RefreshPropertyBlips(); };
    v.push_back(PoAct("Last Location", "Respawn at the nearest hospital.", [set] { set(""); }, g_spawnProp.empty() ? FeText("PM_ON", "On") : ""));
    for (auto &p : PROPS) if (Owns(p.name) && !TYPES[p.type].business) { std::string n = p.name; v.push_back(PoAct(n, "Respawn at " + n + ".", [set, n] { set(n); }, g_spawnProp == n ? FeText("PM_ON", "On") : "")); }
    return v;
}
static std::vector<PoItem> PoRoot() {
    std::vector<PoItem> v;
    v.push_back(PoSub(FeText("PM_JOBS", "Jobs"), "Play, join and find Jobs.", [] {
        std::vector<PoItem> j;
        j.push_back(PoSub(FeText("PM_MISSIONS", "Play Job"), "Choose a Job to host.", PoPlayJob));
        j.push_back(PoSub(FeText("PM_QUICK_PLAY", "Quick Join"), "Join an open Job of the kind you want, or host one.", [] {
            return std::vector<PoItem>{PoAct("Race", "Join a Race.", [] { PoQuick(1); }), PoAct("Mission", "Join a Mission.", [] { PoQuick(0); }), PoAct("Survival", "Join a Survival.", [] { PoQuick(3); }),
                                       PoAct("Deathmatch", "Join a Deathmatch.", [] { PoQuick(2); }), PoAct("Random Job", "Any Job at all.", [] { PoQuick(-1); })};
        }));
        j.push_back(PoSub("Join Players", "The Jobs of the other players in the session.", PoOpenJobs, std::to_string((int)g_corInvites.size() + (int)std::count_if(g_coopJobs.begin(), g_coopJobs.end(), [](const CoopJob &c) {
            return c.host != "you" && !CoronaHidden(c.id); }))));
        j.push_back(PoSub(FeText("PM_TRECENT", "Recently Played Jobs"), "The Jobs you played last.", PoRecent));
        return j;
    }));
    v.push_back(PoSub(FeText("PM_PLYRS", "Players"), "The players in this session.", [] {
        std::vector<PoItem> p;
        FeRow me; me.label = CorMe(); me.value = std::to_string(LevelOf(g_rp));
        PoItem mine; mine.row = me; mine.desc = "You."; p.push_back(mine);
        for (auto &o : CoronaPeers()) {
            unsigned id = o.id;
            p.push_back(PoSub(o.name, o.busy ? "On a Job." : "In freemode.", [id] { return PoPlayer(id); }, std::to_string(o.rank)));
        }
        return p;
    }, std::to_string(1 + (int)CoronaPeers().size())));
    v.push_back(PoSub(FeText("PM_MP_OPTIONS", "Options"), "Your GTA Online options.", [] {
        std::vector<PoItem> o;
        o.push_back(PoAct(g_passive ? FeText("PM_SETTING_PM", "Disable Passive Mode") : FeText("PM_SETTING_0", "Enable Passive Mode"), "In Passive Mode the other players can't hurt you, and you can't use weapons.", [] { TogglePassive(); }));
        o.push_back(PoSub(FeText("PM_SETTING_7", "Spawn Location"), "Where you respawn in freemode.", PoSpawn, g_spawnProp.empty() ? "" : g_spawnProp));
        o.push_back(PoAct(FeText("PM_SETTING_10", "Kill Yourself"), "Respawn at your spawn location.", [] {
            PoClose(); Wait(300);
            if (!InActivity() && CoronaAsk("PM_SET_HELP10", "Selecting this will kill your character and require a respawn. Are you sure you want to do this?")) N(N_SET_ENTITY_HEALTH, Me(), 0, 0, 0);
        }));
        o.push_back(PoAct("Interaction Menu", "Spawn location, style, inventory, vehicles and the rest.", [] { PoClose(); Wait(400); g_wantMenu = true; }));
        return o;
    }));
    v.push_back(PoSub("Creator", "Make your own Races, Deathmatches and Survivals.", PoCreator));
    if (LO().exitToStory) v.push_back(PoAct(FeText("PM_QUIT_MP", "Leave GTA Online"), "Save and go back to Story Mode.", [] {
        PoClose(); Wait(300);
        if (CoronaAsk("", "Are you sure you want to leave GTA Online and return to Story Mode?")) LO().exitToStory();
    }));
    return v;
}

// ---- drawing: the lists and the card
static void PoColumn(int col, const PoLevel &l, bool focus) {
    Fe("SET_DATA_SLOT_EMPTY", {CelI(col)});
    int n = (int)l.items.size(), first = std::clamp(l.sel - PO_VISIBLE / 2, 0, std::max(0, n - PO_VISIBLE));
    for (int i = first; i < n && i < first + PO_VISIBLE; ++i) {
        const PoItem &it = l.items[i];
        bool off = !it.act && !it.sub;
        Fe("SET_DATA_SLOT", {CelI(col), CelI(i - first), CelI(PO_MENU + col), CelI(i), CelI(1), CelI(0), CelI(off ? 0 : 1), CelS(it.row.label), CelI(0), CelI(0), CelS(it.row.value), CelI(116)});
    }
    Fe("DISPLAY_DATA_SLOT", {CelI(col)});
    Fe("SHOW_COLUMN", {CelI(col), CelB(n > 0)});
    if (focus) {
        Fe("SET_COLUMN_FOCUS", {CelI(col), CelB(true), CelB(true), CelB(true)});
        Fe("SET_COLUMN_HIGHLIGHT", {CelI(col), CelI(l.sel - first), CelB(false), CelB(true)});
        Fe("SET_COLUMN_SCROLL", {CelI(col), CelI(l.sel), CelI(n), CelI(PO_VISIBLE)});
    }
    Fe("SET_DESCRIPTION", {CelI(col), CelS(focus && l.sel < n ? l.items[l.sel].desc : ""), CelB(false)});
}
static void PoDraw() {
    int d = (int)g_po.stack.size() - 1;
    if (d < 0) return;
    PoLevel &cur = g_po.stack[d];
    if (d == 0) {
        PoColumn(0, cur, g_po.taken);
        PoLevel next;   // what the row under the cursor holds
        if (cur.sel < (int)cur.items.size() && cur.items[cur.sel].sub) next.items = cur.items[cur.sel].sub();
        PoColumn(1, next, false);
    } else {
        PoColumn(0, g_po.stack[d - 1], false);
        Fe("SET_COLUMN_HIGHLIGHT", {CelI(0), CelI(g_po.stack[d - 1].sel - std::clamp(g_po.stack[d - 1].sel - PO_VISIBLE / 2, 0, std::max(0, (int)g_po.stack[d - 1].items.size() - PO_VISIBLE))), CelB(false), CelB(true)});
        PoColumn(1, cur, true);
    }
    const PoItem *it = cur.sel < (int)cur.items.size() ? &cur.items[cur.sel] : nullptr;
    if (it && it->card) {
        CoronaDef def = it->card();
        std::vector<FeDetail> rows;
        CoronaDetails(def, rows);
        std::string txd, tex;
        g_po.pic = JobPhoto(JobPhotoIdOf(def.key, def.title), txd, tex); g_po.picId = JobPhotoIdOf(def.key, def.title);
        Fe("SET_DATA_SLOT_EMPTY", {CelI(2)});
        Fe("SET_COLUMN_TITLE", {CelI(2), CelS(""), CelS(def.title), CelI(def.community ? 0 : 1), CelS(txd), CelS(tex), CelI(tex.empty() ? 0 : 1), CelI(0)});
        for (int i = 0; i < (int)rows.size(); ++i) {
            if (rows[i].icon >= 0) Fe("SET_DATA_SLOT", {CelI(2), CelI(i), CelI(PO_MENU + 2), CelI(i), CelI(2), CelI(0), CelI(1), CelS(rows[i].left), CelS(rows[i].right), CelI(rows[i].icon), CelI(0), CelB(false)});
            else Fe("SET_DATA_SLOT", {CelI(2), CelI(i), CelI(PO_MENU + 2), CelI(i), CelI(0), CelI(0), CelI(1), CelS(rows[i].left), CelS(rows[i].right)});
        }
        Fe("DISPLAY_DATA_SLOT", {CelI(2)});
        Fe("SHOW_COLUMN", {CelI(2), CelB(true)});
    } else { g_po.pic = -1; Fe("SHOW_COLUMN", {CelI(2), CelB(false)}); }
    Fe("SHOW_COLUMN", {CelI(3), CelB(false)});
    Fe("SHOW_COLUMN", {CelI(4), CelB(false)});
}
static void PoPush(std::function<std::vector<PoItem>()> build) {
    PoLevel l; l.build = build; l.items = build();
    g_po.stack.push_back(l);
    PoDraw();
}
static void PoFocus(bool on) {   // into the lists (Esc, Q and E are ours then) or back to the tabs
    if (on == g_po.taken) return;
    if (on) N(N_TAKE_CONTROL_OF_FRONTEND); else N(N_RELEASE_CONTROL_OF_FRONTEND);
    g_po.taken = on;
    // lights the page or dims it. Hiding the message (each frame, below) would dim it again: SET_DIMMABLE(false) meanwhile
    if (on) { Fe("MENU_SHIFT_DEPTH", {CelI(1), CelB(true), CelB(true)}); Fe("SET_DIMMABLE", {CelB(false)}); }
    else { Fe("SET_DIMMABLE", {CelB(true)}); Fe("MENU_SHIFT_DEPTH", {CelI(-4), CelB(true), CelB(true)}); }
    PoDraw();
}
static void PoPop() {
    g_po.stack.pop_back();
    PoLevel &l = g_po.stack.back();
    l.items = l.build();
    l.sel = std::min(l.sel, std::max(0, (int)l.items.size() - 1));
    PoDraw();
}
static void PoLeave() { if (g_po.taken) N(N_RELEASE_CONTROL_OF_FRONTEND); g_po.on = g_po.taken = false; g_po.releaseAt = g_po.closeAt = 0; g_po.stack.clear(); }
static void PauseOnlineTick() {
    bool up = YouActive() && !g_fe.on && NB(N<int>(N_IS_PAUSE_MENU_ACTIVE)) && N<uint32_t>(N_GET_CURRENT_FRONTEND_MENU_VERSION) == Joaat("FE_MENU_VERSION_MP_PAUSE");
    if (!up) { if (g_po.on || g_po.taken) PoLeave(); g_po.front = false; return; }
    // the menu runs Rockstar's script while the tab is in front (it only has a message for this game); ours draws over it. The
    // script must be left alone: the menu holds on to it, and ending it takes the game down
    static const uint32_t hash = Joaat("pausemenu_multiplayer");
    bool front = N<int>(N_GET_NUMBER_OF_THREADS_RUNNING_THE_SCRIPT_WITH_THIS_HASH, hash) > 0;
    if (front != g_po.front) {
        g_po.front = front;
        Log("pause: the ONLINE tab is %s", front ? "in front" : "away");
        if (front) { g_po.on = true; g_po.openedAt = Now(); g_po.stack.clear(); g_po.fills = 0; g_po.closeAt = 0; }
        else if (g_po.on) { PoLeave(); return; }
    }
    if (NB(N<int>(N_HAS_MENU_LAYOUT_CHANGED_EVENT_OCCURRED))) {
        uint64_t last = 0, menu = 0, item = 0;
        N(N_GET_MENU_LAYOUT_CHANGED_EVENT_DETAILS, &last, &menu, &item);
        Log("pause: layout last %d menu %d item %d", (int)last, (int)menu, (int)item);
    }
    if (!g_po.on) return;
    if (!g_po.taken && Now() - g_po.openedAt > 200 && (JustPressed(205) || JustPressed(206))) { PoLeave(); return; }   // Q / E: another tab
    if (!NB(N<int>(N_IS_FRONTEND_READY_FOR_CONTROL))) return;
    Fe("SHOW_WARNING_MESSAGE", {CelB(false)});   // the script shows it again all the time
    N(N_SET_PM_WARNINGSCREEN_ACTIVE, 0);
    if (g_po.fills < 6 && Now() - g_po.openedAt > 150 + g_po.fills * 250) {   // the page may still be loading: filled again
        ++g_po.fills;
        N(N_PAUSE_MENU_SET_BUSY_SPINNER, 0, 0, 0);
        if (g_po.stack.empty()) PoPush(PoRoot); else PoDraw();
    }
    if (g_po.stack.empty()) return;
    if (g_po.releaseAt) { if (Now() > g_po.releaseAt) { g_po.releaseAt = 0; PoFocus(false); } return; }   // the Esc that left the lists is up again
    FeInput in = FeRead();
    if (!g_po.taken) {
        if (in.back && !g_po.closeAt) g_po.closeAt = Now() + 150;   // Esc on the tab closes the menu; the game itself doesn't always
        if (g_po.closeAt && Now() > g_po.closeAt) { PoClose(); return; }
        if (in.select && Now() - g_po.openedAt > 250) { Sound("SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET"); PoFocus(true); }
        return;
    }
    if (g_po.pic == 0) { std::string a, b; if (JobPhoto(g_po.picId, a, b) != 0) PoDraw(); }   // its photo is here
    PoLevel &l = g_po.stack.back();
    int n = (int)l.items.size();
    if (in.move && n > 1) { l.sel = (l.sel + in.move + n) % n; Sound("NAV_UP_DOWN", "HUD_FRONTEND_DEFAULT_SOUNDSET"); PoDraw(); }
    else if (in.select && l.sel < n) {
        PoItem it = l.items[l.sel];
        Sound(it.act || it.sub ? "SELECT" : "ERROR", "HUD_FRONTEND_DEFAULT_SOUNDSET");
        if (it.sub) PoPush(it.sub);
        else if (it.act) { it.act(); if (g_po.on && !g_po.stack.empty()) { PoLevel &c = g_po.stack.back(); c.items = c.build(); PoDraw(); } }
    } else if (in.back) {
        Sound("BACK", "HUD_FRONTEND_DEFAULT_SOUNDSET");
        if (g_po.stack.size() > 1) PoPop(); else g_po.releaseAt = Now() + 250;
    }
}
