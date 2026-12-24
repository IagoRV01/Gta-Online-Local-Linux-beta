// ---------------------------------------------------------------- Story mode's own scripts, stopped while you are in GTA Online
// Going Online the game ends every story script; here the world stays loaded, so the ones that only serve the campaign are
// stopped by name: character switching, the missions and strangers waiting around the map, friends' calls, texts and e-mails,
// the characters' parked cars, random events, the story races and the story's own interaction menu. Left running: what Online
// needs too (phone, shops, doors and buildings, map icons of the shops, taxis, 911, the military base's wanted level).
// Back in story mode they start again with the stack each one had; they read their progress from the save's globals.
// The ones that own the story itself are not ended but held: main starts the others again every second, and a new
// player_controller_b puts Michael back in your place. The game only steps threads of priority 0 to 2, so a held one has a
// higher number there and goes on from the same instruction when it gets its own back.
static const char *const STORY_HOLD[] = {"main", "player_controller", "player_controller_b", "flow_controller", "selector", "candidate_controller"};
static const int STORY_HELD = 100;   // added to the priority
static const char *const STORY_SCRIPTS[] = {
    "mission_triggerer_A", "mission_triggerer_B", "mission_triggerer_C", "mission_triggerer_D",
    "RandomChar_Controller", "bootycallhandler", "friends_controller", "email_controller", "comms_controller", "flow_help",
    "vehicle_gen_controller", "PI_menu", "cheat_controller", "taxiLauncher", "controller_Races",
    "controller_Trafficking", "photographyMonkey", "letterScraps", "stock_controller", "CompletionPercentage_controller",
    "animal_controller", "ambient_Sonar", "controller_AmbientArea", "pickupVehicles", "autosave_controller", "respawn_controller_sp"};
// started by the ones above or by the map itself (stopped for good: the world starts them again by itself)
static const char *const STORY_PREFIXES[] = {"re_", "launcher_", "ambient_", "rampage", "rcm_", "omega", "epsilon", "ob_sofa_", "bailbond", "drf"};
struct StoryThread { int id, stack; std::string name; int *prio; };
static std::map<std::string, int> g_storyStopped;   // name -> stack
static int g_storyState = 0;
// every script thread the game runs, from its own list (GET_ID_OF... has no stack size)
static std::vector<StoryThread> StoryThreads() {
    static uint8_t *at = EoFind("45 33 F6 8B E9 85 C9 B8 40 5D C6 00");
    std::vector<StoryThread> v;
    if (!at) return v;
    int n = *(uint16_t *)(at + *(int *)(at - 4));                       // movzx edx, [count] just before
    uint8_t **t = *(uint8_t ***)(at + 0x29 + *(int *)(at + 0x25));      // mov rax, [array]
    for (int i = 0; i < n && t; ++i) {
        uint8_t *x = t[i];
        if (!x || !*(int *)(x + 8) || *(int *)(x + 16) == 2) continue;  // empty or ended
        StoryThread s; s.id = *(int *)(x + 8); s.stack = *(int *)(x + 0x58); s.prio = (int *)(x + 0x68);
        const char *name = N<const char *>(N_GET_NAME_OF_SCRIPT_WITH_THIS_ID, s.id);
        s.name = name ? name : "";
        v.push_back(s);
    }
    return v;
}
static void StoryScriptsTick() {
    static int next = 0;
    if (Now() < next) return;
    next = Now() + 1000;
    if (YouActive()) {
        g_storyState = 1;
        std::string log;
        for (const StoryThread &t : StoryThreads()) {
            std::string low = t.name; for (char &c : low) c = (char)std::tolower((unsigned char)c);
            bool keep = true, hold = false;
            for (const char *s : STORY_HOLD) if (!_stricmp(s, t.name.c_str())) hold = true;
            if (hold) { if (*t.prio >= 0 && *t.prio < STORY_HELD) { *t.prio += STORY_HELD; log += " [" + t.name + " held]"; } continue; }
            for (const char *s : STORY_SCRIPTS) if (!_stricmp(s, t.name.c_str())) { keep = false; g_storyStopped[t.name] = t.stack; break; }
            if (keep) for (const char *p : STORY_PREFIXES) if (low.rfind(p, 0) == 0) { keep = false; break; }
            if (keep) continue;
            N(N_TERMINATE_THREAD, t.id);
            log += " " + t.name + "(" + std::to_string(t.stack) + ")";
        }
        if (!log.empty()) Log("story scripts stopped:%s", log.c_str());
    } else if (g_storyState == 1) {
        for (const StoryThread &t : StoryThreads()) if (*t.prio >= STORY_HELD && *t.prio < STORY_HELD + 3) { *t.prio -= STORY_HELD; Log("story script goes on: %s", t.name.c_str()); }
        // one or two at a time as they load
        for (auto it = g_storyStopped.begin(); it != g_storyStopped.end();) {
            const char *s = it->first.c_str();
            if (N<int>(N_GET_NUMBER_OF_THREADS_RUNNING_THE_SCRIPT_WITH_THIS_HASH, Joaat(s)) > 0 || !NB(N<int>(N_DOES_SCRIPT_EXIST, s))) { it = g_storyStopped.erase(it); continue; }
            N(N_REQUEST_SCRIPT, s);
            if (NB(N<int>(N_HAS_SCRIPT_LOADED, s))) {
                int id = N<int>(N_START_NEW_SCRIPT, s, it->second);
                N(N_SET_SCRIPT_AS_NO_LONGER_NEEDED, s);
                Log("story script back: %s (%d, thread %d)", s, it->second, id);
                if (id) { it = g_storyStopped.erase(it); continue; }
            }
            ++it;
        }
        next = Now() + 100;
        if (g_storyStopped.empty()) { g_storyState = 0; Log("story scripts: all back"); }
    }
}
